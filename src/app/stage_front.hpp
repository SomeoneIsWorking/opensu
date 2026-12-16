// stage_front — the one window the game stage puts in front (`GAMESCOPECTRL_BASELAYER_WINDOW`):
// openSU's browser while it is open, else the game in front while several run; with neither,
// Gamescope picks. Inside Gamescope on Linux (`stage_front_gamescope.cpp`); elsewhere there is
// nothing to set (`stage_front_none.cpp`).
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "display/game_display.hpp"
#include "launch/process_id.hpp"

namespace opensu::app {

class StageFront {
  public:
    /// Who wants a window in front; the browser leads.
    enum class Layer : std::uint8_t { Game, Browser };

    StageFront() = default;
    StageFront(const StageFront&) = delete;
    StageFront& operator=(const StageFront&) = delete;
    StageFront(StageFront&&) = delete;
    StageFront& operator=(StageFront&&) = delete;
    virtual ~StageFront() = default;

    /// `layer` wants the first window one of `pids` owns in front; none lets go. Main loop only.
    virtual void want(Layer layer, std::vector<launch::ProcessId> pids) = 0;
    /// Puts the leading wanted window in front once it shows, or lets go when none is wanted.
    /// Each turn of the loop.
    virtual void service() = 0;
};

/// The front of the stage `stage`; one that sets nothing where openSU hosts no games.
[[nodiscard]] std::unique_ptr<StageFront> openStageFront(const display::GameDisplay& stage);

} // namespace opensu::app
