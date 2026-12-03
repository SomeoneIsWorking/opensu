// hosted_input — the player's keyboard and mouse played into the stage while a game there has the
// controls: the window's keys held and its pointer over the stage's picture, which fills the
// window, through `stream::ScreenInput`, as motion while the game hides its cursor (one that locks
// the mouse); everything let go while a menu is up. The pads are the
// game's own virtual pads (`PadOwner`) and the shortcuts come through `GameKeys`, as in the shared
// Gamescope (docs/plans/painted-wall-hosts-game-view.md).
#pragma once

#include <cstdint>
#include <vector>

#include "display/game_display.hpp"
#include "gpu2d/gpu_window.hpp"
#include "remote_input.hpp"
#include "shell_window.hpp"
#include "stream/game_window.hpp"
#include "stream/screen_input.hpp"

namespace paintedwall::app {

class HostedInput {
  public:
    /// Opens the stage's keyboard and pointer; throws std::runtime_error when it cannot.
    explicit HostedInput(const display::GameDisplay& stage);

    /// Whether the game hides its cursor now, so the window holds the pointer and sends motion.
    [[nodiscard]] bool hidesCursor() {
        return window_.hidesCursor();
    }

    /// The window's pointer this frame, over a window of `window` pixels; its motion while
    /// `held`.
    void pointer(const PointerFrame& frame, gpu2d::PixelSize window, bool held);
    /// Once a frame: with `controls` the keys held go to the stage with the pointer, without
    /// everything is let go.
    void send(bool controls, const std::vector<std::uint8_t>& keysHeld);

  private:
    /// Its pad half is unused: the pads reach the game as virtual pads.
    RemoteInput input_;
    stream::ScreenInput screen_;
    stream::GameWindow window_;
};

} // namespace paintedwall::app
