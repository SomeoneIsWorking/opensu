// stage_front — the one window the game stage puts in front (`GAMESCOPECTRL_BASELAYER_WINDOW`):
// openSU's browser while it is open, else the window the player picked of the game in front, else
// that game's while several run; with none of them, Gamescope picks. Inside Gamescope on Linux
// (`stage_front_gamescope.cpp`); elsewhere there is nothing to set (`stage_front_none.cpp`).
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "display/game_display.hpp"
#include "launch/process_id.hpp"

namespace opensu::app {

/// A window of the game in front.
struct StageWindow {
    std::uint64_t id{};
    /// Empty when the window has none, or it cannot be read.
    std::string title{};
    /// The stage shows it now.
    bool inFront{false};
};

/// Main loop only.
class StageFront {
  public:
    /// The processes of the game in front.
    using GameProcesses = std::function<std::vector<launch::ProcessId>()>;

    StageFront() = default;
    StageFront(const StageFront&) = delete;
    StageFront& operator=(const StageFront&) = delete;
    StageFront(StageFront&&) = delete;
    StageFront& operator=(StageFront&&) = delete;
    virtual ~StageFront() = default;

    /// The browser, whose processes are `pids`, wants its first window in front, before any game;
    /// none lets go.
    virtual void wantBrowser(std::vector<launch::ProcessId> pids) = 0;
    /// The game in front is `game` by id, empty while none runs; `amongOthers` while others run
    /// beside it, so its window has to be named.
    virtual void follow(std::string_view game, bool amongOthers) = 0;
    /// The windows of the game in front the player can switch between; none when it has fewer
    /// than two.
    [[nodiscard]] virtual std::vector<StageWindow> windows() = 0;
    /// `window`'s title; empty when it has none, or it cannot be read.
    [[nodiscard]] virtual std::string title(std::uint64_t window) = 0;
    /// Puts `window` of the game in front before its others until it closes; a window the game
    /// opens meanwhile still comes to the front. False when it closed already.
    virtual bool pick(std::uint64_t window) = 0;
    /// Puts the leading window in front once it shows, or lets go when none leads. Each turn of
    /// the loop.
    virtual void service() = 0;
};

/// The front of the stage `stage`; one that sets nothing where openSU hosts no games. `processes`
/// is asked only when a window's owner matters.
[[nodiscard]] std::unique_ptr<StageFront> openStageFront(const display::GameDisplay& stage,
                                                         StageFront::GameProcesses processes);

} // namespace opensu::app
