// game_launch — the games the shell runs, any number at once: each started on a thread of its own
// through the handoff in a `launch::Handoff::Run` of its own, the one in front (the player's last
// choice), whether any or a given one is launching or running for any reader, cancelling or
// closing the one in front or one by id, suspending one (held still and shown nowhere, it counts as
// no game that plays until it is brought to front again), and each end told to the loop through the
// mailbox (the toast `game_end` words) and `takeEnded`. The shell is hidden while any of them shows
// a window. Destroying it closes every game and joins their threads, so the handoff, mailbox and
// runner session the threads use must outlive it.
#pragma once

#include <chrono>
#include <cstddef>
#include <deque>
#include <filesystem>
#include <functional>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "embed_socket.hpp"
#include "launch/handoff.hpp"
#include "launch_mailbox.hpp"
#include "library/emulator_launch_config.hpp"
#include "library/game.hpp"
#include "observe/observable.hpp"
#include "retro_session.hpp"

namespace opensu::app {

class GameLaunch {
  public:
    /// Turns a conversion into the zip to start, on the launch's thread; nothing, with `error`.
    using Convert = std::function<std::optional<std::filesystem::path>(
        const library::RomConversion& conversion, std::string& error)>;

    /// `embed` tells a Wine game shown inside the shell's window apart from one still loading.
    GameLaunch(launch::Handoff& handoff, LaunchMailbox& mailbox, RetroSession& retro,
               const EmbedSocket& embed) noexcept
        : handoff_{handoff}, mailbox_{mailbox}, retro_{retro}, embed_{embed} {
    }
    GameLaunch(const GameLaunch&) = delete;
    GameLaunch& operator=(const GameLaunch&) = delete;
    /// Closes every game, as from a menu, and waits until each end has been told.
    ~GameLaunch();

    /// Starts `game` in front with each "NAME=value" of `environment` added to its environment;
    /// `onRunner` when it runs on openSU's own runner, whose one session (`RetroSession`) it then
    /// holds. False when it may not start beside the games here (`admits`). `convert` serves a
    /// game whose launch has a conversion; `setup` writes its emulator's settings first
    /// (`library::writeLaunchSettings`). Main loop only.
    bool start(library::Game game, std::vector<std::string> environment, bool onRunner,
               Convert convert = {}, std::optional<library::LaunchSetup> setup = {});
    /// Why `game` may not start beside the games here, or empty when it may: it runs already, it
    /// or one here runs on openSU's own runner, which plays one game alone, or `settings` (where
    /// its emulator keeps the settings its launch writes) are those of a game here. Main loop
    /// only.
    [[nodiscard]] std::string admits(const library::Game& game, bool onRunner,
                                     const std::filesystem::path& settings) const;
    /// Whether any game is launching or running, a suspended one aside. Any thread.
    [[nodiscard]] bool running() const;
    /// How many games are launching or running, the suspended ones aside. Any thread.
    [[nodiscard]] std::size_t count() const;
    /// Whether no game is here, not even a suspended one. Any thread.
    [[nodiscard]] bool none() const;
    /// Whether `game` is launching or running, or suspended.
    [[nodiscard]] bool runs(const library::Game& game) const;
    /// The game in front: the one the player chose last among those running, else the one started
    /// last. Main loop only.
    [[nodiscard]] const library::Game& front() const noexcept {
        return front_.game;
    }
    /// When the game in front was asked for. Main loop only.
    [[nodiscard]] std::chrono::system_clock::time_point started() const noexcept {
        return front_.started;
    }
    /// A game launching or running and when it was asked for.
    struct Running {
        library::Game game;
        std::chrono::system_clock::time_point started;
        /// The group it runs in (`launch::Handoff::Run::group`); empty for a Steam game.
        std::string group;
        bool suspended{false};
    };
    /// Every game launching, running or suspended, in the order they were started. Main loop only.
    [[nodiscard]] std::vector<Running> games() const;
    /// The ids of the games launching or running, in that order, to watch: a game goes as
    /// `takeEnded` gives it. Main loop only.
    [[nodiscard]] const observe::Observable<std::vector<std::string>>& playing() const noexcept {
        return playing_;
    }
    /// The ids of the suspended games, to watch. Main loop only.
    [[nodiscard]] const observe::Observable<std::vector<std::string>>& waiting() const noexcept {
        return waiting_;
    }
    /// Puts the running game `id` in front, a suspended one going on; false when no such game runs.
    /// Main loop only.
    bool bringToFront(const std::string& id);
    /// Whether `suspend` can take the running game `id`: it shows itself, and runs in a scope of
    /// its own or on openSU's own runner. Main loop only.
    [[nodiscard]] bool canSuspend(const std::string& id);
    /// Suspends the running game `id`: held still, out of front and out of `running`. False when it
    /// has shown no window yet or cannot be held (`launch::Handoff::Run::freeze`). Main loop only.
    bool suspend(const std::string& id);
    /// The cgroup folder of the running game `id`'s scope; empty when it has none or runs on
    /// openSU's own runner. Main loop only.
    [[nodiscard]] std::filesystem::path groupFolder(const std::string& id);
    /// Whether the game `id` is suspended. Any thread.
    [[nodiscard]] bool suspended(const std::string& id) const;
    /// The processes of the game in front (`launch::Handoff::Run::processes`). Main loop only.
    [[nodiscard]] std::vector<launch::ProcessId> processes();
    /// The processes of every game here. Main loop only.
    [[nodiscard]] std::vector<launch::ProcessId> allProcesses();
    /// Whether `pid` is a process of a game here (`launch::Handoff::Run::owns`). Main loop only.
    [[nodiscard]] bool owns(launch::ProcessId pid);
    /// Whether `pid` is a process of the running game `id`. Main loop only.
    [[nodiscard]] bool owns(const std::string& id, launch::ProcessId pid);
    /// The processes of the running game `id`; none when no such game runs. Main loop only.
    [[nodiscard]] std::vector<launch::ProcessId> processes(const std::string& id);
    /// Holds the running game `id` still, or lets it go (`launch::Handoff::Run::freeze`). Main
    /// loop only.
    bool freeze(const std::string& id, bool frozen);
    /// A game whose launch ended since last asked, once each, oldest first; the game in front
    /// moves to the one started last of those left. Main loop only.
    [[nodiscard]] std::optional<library::Game> takeEnded();
    /// Whether the game in front runs and shows no picture just now. Main loop only.
    [[nodiscard]] bool frontIsBlank() const;
    /// Abandons the launch in front while its game has not appeared yet, such as one waiting on a
    /// Steam update; its end is told as cancelled. Main loop only.
    void cancel();
    /// Ends the game in front, from a menu. Main loop only.
    void close();
    /// Ends the game `id`; false when no such game runs. `why` is told with its end when openSU
    /// itself closes it. Main loop only.
    bool close(const std::string& id, const std::string& why = {});
    /// Ends every game here. Main loop only.
    void closeAll();

  private:
    /// One launch: the game, its run and its thread.
    struct Slot {
        explicit Slot(const launch::Handoff& handoff) : run{handoff} {
        }
        library::Game game;
        std::chrono::system_clock::time_point started{};
        /// Drawn in the shell's own window (`hostedLaunch`).
        bool hosted{false};
        /// On openSU's own runner, holding `RetroSession`.
        bool runner{false};
        /// Where its emulator keeps the settings `setup` wrote; empty for none.
        std::filesystem::path settings;
        launch::Handoff::Run run;
        /// Under `mutex_`.
        bool running{true};
        bool cancelled{false};
        std::string closedFor;
        bool shown{false};
        /// It has shown itself and shows no picture now (`launch::Handoff::Hooks::blank`).
        bool blank{false};
        bool suspended{false};
        /// Last, so it is joined before the rest of the slot goes.
        std::jthread thread;
    };

    /// Notes which games run for `playing`.
    void notePlaying();
    /// Whether `slot` plays: it launches or runs, and is not suspended. Under `mutex_`.
    [[nodiscard]] static bool plays(const Slot& slot) noexcept {
        return slot.running && !slot.suspended;
    }
    /// `slot` as `games` tells it. Under `mutex_`.
    [[nodiscard]] static Running runningOf(const Slot& slot);
    /// Holds `slot`'s game still or lets it go: openSU's own runner does it itself and goes on
    /// answering. Whether it took. Under `mutex_`.
    bool hold(Slot& slot, bool held);
    /// Tells the loop whether any game that plays shows a window. Under `mutex_`.
    void tellShowing();
    /// The game started last of those that play comes to front when the one there does not. Under
    /// `mutex_`.
    void frontMovesOn();
    /// The slot of the running game `id`, or null. Under `mutex_`.
    Slot* find(const std::string& id);
    /// The game `slot` runs, shown or not: the shell is hidden while any game shows.
    void shown(Slot& slot, bool shows);
    /// The player's answer to the `question` `slot`'s launch waits on.
    std::optional<launch::SteamLaunchReply> ask(Slot& slot,
                                                const launch::SteamLaunchQuestion& question);
    /// Waits for that answer: its value, or nothing when the player cancelled or closed the game.
    std::optional<std::string> awaitAnswer(Slot& slot, const launch::SteamLaunchQuestion& question);
    /// Has `game`'s plugin say what starts it (`LaunchSpec::ask`) and makes it start so, its
    /// variables before those in `environment`; false with `failure`, or when the player closed it
    /// instead.
    bool askCommand(Slot& slot, library::Game& game, std::vector<std::string>& environment,
                    std::string& failure);
    /// Runs `slot`'s launch to its end; on its thread.
    void run(Slot& slot, const std::vector<std::string>& environment, const Convert& convert,
             const std::optional<library::LaunchSetup>& setup);

    launch::Handoff& handoff_;
    LaunchMailbox& mailbox_;
    RetroSession& retro_;
    const EmbedSocket& embed_;
    /// The game in front; kept as the last one when none runs. Main loop only.
    Running front_;
    observe::Observable<std::vector<std::string>> playing_;
    observe::Observable<std::vector<std::string>> waiting_;
    mutable std::mutex mutex_;
    std::deque<library::Game> ended_;
    /// Stable addresses: each thread holds its slot. Added and removed on the main loop only;
    /// last, so every thread is joined before anything it reads goes.
    std::list<Slot> slots_;
};

} // namespace opensu::app
