// game_mouse — the game's mouse moved and clicked by openSU, for the pads (`PadMouse`): inside
// Gamescope on Linux, Gamescope's own pointer through its input emulation (`session::EiInput`),
// which reaches the window it focused; relative motion keeps a game's pointer lock. Elsewhere there
// is none (`game_mouse_none.cpp`). What is made before Gamescope hands over its device is dropped.
#pragma once

#include <memory>

#include "display/game_display.hpp"
#include "input/button_map.hpp"

namespace opensu::app {

class GameMouse {
  public:
    virtual ~GameMouse() = default;
    GameMouse() = default;
    GameMouse(const GameMouse&) = delete;
    GameMouse& operator=(const GameMouse&) = delete;
    GameMouse(GameMouse&&) = delete;
    GameMouse& operator=(GameMouse&&) = delete;

    /// Moves the mouse by `dx`, `dy` counts, right and down positive.
    virtual void nudge(int dx, int dy) = 0;
    /// Puts the mouse at `x`, `y` across and down the stage's picture, each 0 to 1.
    virtual void point(double x, double y) = 0;
    /// Presses or lets go of `button`.
    virtual void press(input::MouseButton button, bool down) = 0;
    /// Turns the wheel by `notches`, positive away from the player.
    virtual void turn(int notches) = 0;
    /// Whether the mouse can be moved yet.
    [[nodiscard]] virtual bool ready() = 0;
    /// Whether the game hides its cursor, as one that reads only motion does.
    [[nodiscard]] virtual bool hidesCursor() = 0;
};

/// Whether openSU can move the mouse of the games on its Gamescope here.
[[nodiscard]] bool movesGameMouse(bool onGamescope) noexcept;
/// The mouse of the games on the Gamescope stage `stage`; throws std::runtime_error saying why it
/// cannot.
[[nodiscard]] std::unique_ptr<GameMouse> openGameMouse(const display::GameDisplaySource& stage);

} // namespace opensu::app
