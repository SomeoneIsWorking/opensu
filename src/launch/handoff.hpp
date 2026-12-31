// launch — starts a game inside an instance and hides the shell until it is over.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

#include "display/game_display.hpp"
#include "game_places.hpp"
#include "game_windows.hpp"
#include "launch_progress.hpp"
#include "library/game.hpp"
#include "process_launcher.hpp"
#include "proton_wait.hpp"
#include "session_join.hpp"
#include "shared_sessions.hpp"
#include "steam_ask.hpp"
#include "steam_gate.hpp"

namespace opensu::launch {

/// A launch that cannot be attempted.
struct Error {
    std::string id;
    std::string reason;

    [[nodiscard]] std::string message() const;
};

/// Starts games, each in a `Run` of its own, any number at once. A Steam game is handed to the
/// Steam client openSU owns, which runs it in its own scope; any other game runs in its run's
/// ProcessLauncher.
class Handoff {
  public:
    /// One launch: its group and whether it was asked to end. Outlives the start() it is given
    /// to; reusable for one start() at a time.
    class Run {
      public:
        explicit Run(const Handoff& handoff) : instance_{handoff.containment_} {
        }
        /// Ends this launch and returns at once, from any thread: the thread in start() stops the
        /// instance (SIGTERM to every process in it, SIGKILL to what is left after the scope's
        /// 5 s), or ends a Steam launch (`endSteamLaunch`: Steam's launch cancelled, the game's
        /// whole process tree SIGKILLed, the client left running), waits for it to go, calls
        /// `show` and returns.
        void forceClose();
        /// Whether it was asked to end. Any thread.
        [[nodiscard]] bool closing() const noexcept {
            return forced_.load();
        }
        /// Sleeps one poll interval, or less when forceClose() wakes it.
        void pause(std::chrono::milliseconds interval);
        /// The same, ended early once `seen`, asked often.
        void pauseUntil(std::chrono::milliseconds interval, const std::function<bool()>& seen);
        /// The game's processes: its launch group's, whatever the started program exec'd into,
        /// and every tree its hint names. Any thread.
        [[nodiscard]] std::vector<ProcessId> processes(const library::Game& game);
        /// Whether `pid` is one of them, without looking for the others. Any thread.
        [[nodiscard]] bool owns(const library::Game& game, ProcessId pid);
        /// The scope the last start() ran its game in (`<session>-game-N.scope`); empty for a
        /// Steam game or before one started. Any thread.
        [[nodiscard]] std::string group() const;
        /// Holds the game's whole scope still, or lets it go; whether it took: never for a Steam
        /// game, one of no scope or one asked to end. Ending the launch lets it go first. Any
        /// thread.
        bool freeze(const library::Game& game, bool frozen);

      private:
        friend class Handoff;
        /// Whether the started process, now gone, left the game in the group: a process there the
        /// hint names or with a window. Anything else there (a build's server) is not the game.
        [[nodiscard]] bool handedOn(const library::Game& game, GameWindows* windows);
        /// Whether the game has ended and only Proton waits on (`ProtonWait`).
        [[nodiscard]] bool leftToProton();

        /// Where the game shows when that is a display of its own; before `instance_`, so the game
        /// ends first.
        std::unique_ptr<GamePlace> place_;
        ProcessLauncher instance_;
        ProtonWait protonWait_;
        std::atomic<bool> forced_{false};
        std::mutex wakeMutex_;
        /// Requested with `forced_`, for what a start waits on; under `wakeMutex_`, anew each
        /// start.
        std::stop_source stop_;
        std::condition_variable wake_;
        mutable std::mutex groupMutex_;
        std::string group_;
        /// The file this launch's program tells its steps in (`LaunchSpec::steps`); empty for none.
        std::filesystem::path steps_;
        /// The session of a game started beside its start (`SharedSession::startsBeside`).
        SessionJoin join_;
        /// A process of the scope held still, 0 for none; under `groupMutex_`.
        ProcessId frozen_{0};
    };

    /// How long a game has to appear in the process table after the launcher
    /// starts, and how long a Steam launch waits for the client to be ready. A
    /// launcher that stays alive without ever running the game must not hold the
    /// launch open for the whole watch timeout.
    static constexpr std::chrono::seconds startTimeout{std::chrono::minutes{3}};
    /// How long a running game may show no picture before `Hooks::blank`: a game that makes its
    /// window anew takes less.
    static constexpr std::chrono::milliseconds blankAfter{1000};
    /// The same for a game with no program left, which a launcher handing over to it leaves for
    /// less.
    static constexpr std::chrono::milliseconds leftAfter{300};

    /// `executablePath` is where a launch's program is looked up; `session` names
    /// the scopes (`<session>-game-N.scope`); `steam` is the client Steam games wait for;
    /// `windows` tells when a game shows a window, or is null where there is no display to
    /// watch, and a game then counts as shown once it runs; `outputDir` holds each launch's
    /// output (`<session>-game-N.log`) where the launcher keeps none
    /// (`ProcessLauncher::keepsOutput`); `containment` holds each game (`chooseContainment`);
    /// `display` is where the games show, but for one `places` gives a display of its own: a game
    /// Steam does not start, that shares no session (`LaunchSpec::shared`) and that the shell's own
    /// window does not show (`Hooks::shown`). Null for none.
    Handoff(std::vector<std::filesystem::path> executablePath, std::string session,
            SteamGate& steam, GameWindows* windows, std::filesystem::path outputDir,
            Containment containment, display::GameDisplaySource display,
            GamePlaces* places = nullptr);

    /// What a launch tells its caller, from the thread running start().
    struct Hooks {
        /// The game shows a window.
        std::function<void()> hide;
        /// The game that `hide` announced is over.
        std::function<void()> show;
        /// How the launch is getting on until then; called on each change.
        std::function<void(const LaunchProgress&)> progress;
        /// The player's answer to what Steam's launch asks and waits on: called again and again
        /// while the game waits, nothing until the player has answered. Cancelling ends the launch
        /// as forceClose() does. Only asked of a client openSU owns, whose own question no one
        /// sees.
        SteamAsk::Player question{};
        /// A game in a ProcessLauncher is over without forceClose(): how its started process ended
        /// (`ProcessLauncher::exitStatus`), called before start() returns.
        std::function<void(int exitStatus)> ended;
        /// Whether a game drawing in the shell's own window has shown itself, asked in place of
        /// the display; empty otherwise.
        std::function<bool()> shown;
        /// Whether the game `hide` announced shows a picture now, where every one is reported;
        /// empty otherwise. Any thread.
        std::function<bool()> pictured;
        /// That game has shown no picture for `blankAfter`, or has `left` for `leftAfter`; false
        /// when it shows one again.
        std::function<void(bool)> blank;
        /// The file such a game's log goes to; empty for none.
        std::filesystem::path log{};
        /// Whether a game shown inside the shell's window through another channel than the
        /// display (macOS's embedded Wine windows) has reported a window, asked besides the
        /// display; empty otherwise. Any thread.
        std::function<bool()> embedded;
        /// Whether such a game's programs have all closed while its launcher is still at work;
        /// empty otherwise. Any thread.
        std::function<bool()> left;
    };

    /// Starts a game, calls `hide` once it shows a window, waits for it to finish,
    /// then calls `show`. Blocks until then, so callers run it off the main thread. Each
    /// "NAME=value" of `environment` is added to a game opensu starts itself; a
    /// Steam game gets the client's environment.
    ///
    /// A Steam game first waits for the client to be ready (cancellable by
    /// the run's forceClose()), then asks Steam to run it (`requestSteamRun`); the client is left
    /// running when the game ends. Anything else runs directly in a ProcessLauncher, stopped when
    /// the game leaves.
    ///
    /// The wait is two phases, not a wait on the child: a launcher may hand off
    /// and exit at once. The game appears and shows a window, then leaves. It also ends
    /// when the instance is gone, or when the run's forceClose() is called. The game must appear
    /// within startTimeout, a timeout that does not run while Steam is updating it or
    /// working through its launch; once it runs, it may load for as long as it likes.
    ///
    /// A Steam game is followed through Steam's own launch: its tasks are the progress,
    /// its error is the failure, and the game is over once Steam says it no longer runs and
    /// none of its processes remain. A game Steam already runs is returned to, not
    /// launched again.
    bool start(Run& run, const library::Game& game, const Hooks& hooks,
               const std::vector<std::string>& environment, std::string& failure);

    /// What games of one place share, for what else needs a place's session up.
    [[nodiscard]] SharedSessions& sharedSessions() noexcept {
        return shared_;
    }

  private:
    /// How a launch got on: Returned is a game Steam already ran, which was not asked for again.
    enum class Begun : std::uint8_t { Started, Returned, Cancelled, Failed };
    /// How the wait for the game's window ended.
    enum class Shown : std::uint8_t { Window, Forced, Failed };
    /// The windows of where `run`'s game shows; null where there is no display to watch.
    [[nodiscard]] GameWindows* windowsOf(const Run& run) const;
    /// Reports a progress line once per change.
    using Report = std::function<void(const LaunchProgress&)>;

    /// Asks the Steam client to run the game, once it is ready. `baseline` is Steam's last
    /// launch action for the game before this one.
    Begun beginSteam(Run& run, const library::Game& game, const Hooks& hooks, int& baseline,
                     std::string& failure);
    /// Starts the game in a ProcessLauncher of its own.
    Begun beginScope(Run& run, const library::Game& game, const Hooks& hooks,
                     const std::vector<std::string>& environment, std::string& failure);

    /// Phase one for a Steam game: Steam's launch, then the game's window.
    Shown awaitSteamWindow(Run& run, const library::Game& game, int baseline, const Hooks& hooks,
                           const Report& report, std::string& failure);
    /// What the program of `run` says it is working at before the game; empty for nothing.
    [[nodiscard]] static std::string step(const Run& run, const library::Game& game);
    /// Phase one for a game in a ProcessLauncher: it appears, then shows a window.
    Shown awaitScopeWindow(Run& run, const library::Game& game, const Hooks& hooks,
                           const Report& report, std::string& failure);
    /// Ends a Steam launch after forceClose(): asks Steam to drop each unfinished action of this
    /// launch and ends the game's processes whenever they show, until Steam has taken the request
    /// (`requested`: this launch asked it to run the game), has no action of it pending, does not
    /// run the game and none of its processes remain.
    void endSteamLaunch(const library::Game& game, int baseline, bool requested);
    /// Phase two: waits for the game to leave, telling `hooks` when it shows no picture. Whether
    /// only Proton is left.
    bool awaitEnd(Run& run, const library::Game& game, bool viaSteam, const Hooks& hooks);
    /// Phase two: whether the game is still there. A game in a ProcessLauncher is there while its
    /// started process runs, then while that handed it on (`Run::handedOn`).
    [[nodiscard]] bool stillRunning(Run& run, const library::Game& game, bool viaSteam);

    std::vector<std::filesystem::path> executablePath_;
    std::string session_;
    std::filesystem::path outputDir_;
    /// Where games show, whose environment every launch gets.
    display::GameDisplaySource display_;
    SteamGate& steam_;
    GameWindows* windows_;
    GamePlaces* places_;
    Containment containment_;
    std::atomic<unsigned> launches_{0};
    /// What games of one place share; their games join before or beside their start and
    /// leave once over.
    SharedSessions shared_;
};

} // namespace opensu::launch
