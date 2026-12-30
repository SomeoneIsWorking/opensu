// now_playing_controller — the Now playing page's contents and buttons, what openSU runs in three
// sections. Games: the game running here and each paired openSU's game its listing names players
// for (`library::runsOnItsHost`), with where it runs, how long it has and who plays it. Apps and
// Services: the other scopes of openSU's session (the browser; the stage, Steam), each with since
// when and its CPU and memory (`TaskSampler`). Its advanced view adds every process on the
// machine. Resume brings the game here back; Play here starts a paired one through the normal
// launch path, which asks first when another profile plays it (`BusyHost`); Close asks, then ends
// the game here or asks its host to (`BusyHost::closeThere`); Stop closes the browser through its
// owner, and asks before stopping another scope or one of the player's own processes.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "library/game.hpp"
#include "task_board.hpp"
#include "task_sampler.hpp"
#include "ui/screen_images.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

/// A game running here, as the page shows it.
struct NowPlayingHere {
    library::Game game;
    std::chrono::system_clock::time_point started;
    /// The scope it runs in, whose cost it shows; empty for none.
    std::string scope;
    /// Held still behind another game.
    bool paused{false};
    /// Suspended until someone resumes it.
    bool suspended{false};
    /// The profiles playing a seat in it.
    std::vector<std::string> players;
};

enum class NowPlayingAction : std::uint8_t { Resume, PlayHere, Close, Stop };

/// What a button says.
[[nodiscard]] std::string_view label(NowPlayingAction action) noexcept;

/// One running game as the page shows it.
struct NowPlayingEntry {
    /// The game's id; `scope:<unit>` for a scope, `pid:<pid>` for a process.
    std::string key{};
    TaskSection section{TaskSection::Games};
    std::string title{};
    /// Its cover, else its wide picture; empty for none.
    std::filesystem::path cover{};
    /// "Here", or "On <device>"; a process's user.
    std::string where{};
    /// "Running 1 h 5 min", "Just started", or "Running" when its start is not known; empty for a
    /// process.
    std::string running{};
    /// "Played by Ana and Ben", "Played by 2 players"; empty for what no one plays.
    std::string players{};
    /// Its CPU and memory (`costText`); empty when not known.
    std::string cost{};
    std::vector<NowPlayingAction> actions{};

    bool operator==(const NowPlayingEntry&) const = default;
};

/// What the entries are read from.
struct NowPlayingLook {
    /// The games running here, the one in front first.
    std::span<const NowPlayingHere> here{};
    /// The library, paired openSUs' games among them.
    std::span<const library::Game> games{};
    /// The profile playing here.
    std::string profile{};
    /// A profile's name by its id; empty for one not here.
    std::function<std::string(const std::string& id)> nameOf{};
    std::chrono::system_clock::time_point now{};
    /// The session's scopes and, in the advanced view, every process.
    std::span<const ScopeTask> scopes{};
    std::span<const ProcessTask> processes{};
};

/// The games running here first (each with its scope's cost), then each paired openSU's running
/// game in library order, then the session's apps and services, then the processes.
[[nodiscard]] std::vector<NowPlayingEntry> nowPlayingEntries(const NowPlayingLook& look);

class NowPlayingController {
  public:
    struct Sources {
        /// The games running here, the one in front first.
        std::function<std::vector<NowPlayingHere>()> here;
        std::function<const std::vector<library::Game>&()> games;
        /// The profile playing here.
        std::function<std::string()> profile;
        /// A profile's name by its id; empty for one not here.
        std::function<std::string(const std::string& id)> nameOf;
    };

    struct Hooks {
        /// Brings the game `id` running here into view, in front.
        std::function<void(const std::string& id)> resume;
        /// Ends the game `id` running here.
        std::function<void(const std::string& id)> closeHere;
        /// Starts a paired openSU's game here through the normal launch path.
        std::function<void(const library::Game& game)> playHere;
        /// Asks a paired openSU to close its game for `profile`.
        std::function<void(const library::Game& game, const std::string& profile)> closeThere;
        /// Closes openSU's browser.
        std::function<void()> stopBrowser;
    };

    /// The page goes on `navigator`'s stack, under `chrome`.
    NowPlayingController(gpu2d::ui::Navigator& navigator, const ui::Chrome& chrome,
                         ui::ScreenImages& images, audio::SdlSoundPlayer& sounds,
                         TaskSampler& tasks, Sources sources, Hooks hooks)
        : navigator_{navigator}, chrome_{chrome}, images_{images}, sounds_{sounds}, tasks_{tasks},
          sources_{std::move(sources)}, hooks_{std::move(hooks)} {
    }

    void open();
    /// Closes the page with iiSU's Close sound.
    void close();
    [[nodiscard]] bool isOpen() const;
    /// Reads the running games and tasks again while the page is open, and stops the looking when
    /// it is not. Main loop only, each pass.
    void service();
    [[nodiscard]] const std::vector<NowPlayingEntry>& entries() const noexcept {
        return entries_;
    }
    /// Does button `action` of the entry `key`.
    void press(const std::string& key, std::size_t action);
    /// Asks whether to close the game `id`, running or suspended here or on a paired openSU, the
    /// page open or not.
    void askToClose(const std::string& id);
    /// Whether the advanced view lists every process.
    [[nodiscard]] bool everyProcess() const noexcept {
        return everyProcess_;
    }
    /// Turns the advanced view on or off.
    void showEveryProcess(bool shown);

  private:
    /// Asks before closing `entry`'s game.
    void confirmClose(const NowPlayingEntry& entry);
    /// Reads the running games again.
    void refresh();
    /// Whether the game `id` runs or is suspended here.
    [[nodiscard]] bool runsHere(const std::string& id) const;
    /// Stops `entry`'s scope or process, asking first where work could be lost.
    void stop(const NowPlayingEntry& entry);

    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
    audio::SdlSoundPlayer& sounds_;
    TaskSampler& tasks_;
    Sources sources_;
    Hooks hooks_;
    std::vector<NowPlayingHere> here_;
    std::vector<NowPlayingEntry> entries_;
    TaskSampler::Board board_;
    bool everyProcess_{false};
};

} // namespace opensu::app
