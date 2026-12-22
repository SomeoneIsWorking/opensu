// setup_window_follow — whether the game in front shows a known setup window
// (`library::SetupWindows`), from the window the stage has focused: read as the focus moves, and
// about once a second while it stays, since a program may name its window after showing it.
#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "display/focus.hpp"
#include "launch/process_id.hpp"
#include "library/game.hpp"
#include "library/setup_windows.hpp"

namespace opensu::app {

class SetupWindowFollow {
  public:
    using Clock = std::chrono::steady_clock;

    struct Hooks {
        /// A window's title; empty when it cannot be told.
        std::function<std::string(std::uint64_t window)> title;
        /// The file name of a process's program.
        std::function<std::string(launch::ProcessId pid)> program;
    };

    SetupWindowFollow(library::SetupWindows known, Hooks hooks);

    /// Once a frame: `game` is in front, null for none, and `focused` is its focused window,
    /// nothing while another's is. The id of the game whose setup window shows; empty for none.
    [[nodiscard]] const std::string& follow(const library::Game* game,
                                            const std::optional<display::FocusedWindow>& focused,
                                            Clock::time_point now);

  private:
    library::SetupWindows known_;
    Hooks hooks_;
    /// The game and window last read, and when to read them again.
    std::string game_;
    std::uint64_t window_{0};
    Clock::time_point readAgain_{};
    std::string shows_;
};

} // namespace opensu::app
