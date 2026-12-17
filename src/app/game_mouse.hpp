// game_mouse — the game's mouse moved by openSU, for the gyro mouse (`input::GyroPointer`,
// docs/plans/gyro-mouse-on-hold.md): inside Gamescope on Linux, relative motion of Gamescope's own
// pointer through its input emulation (`session::EiInput`), which reaches the window it focused and
// keeps a game's pointer lock; elsewhere there is none (`game_mouse_none.cpp`). Motion made before
// Gamescope hands over its device is dropped.
#pragma once

#include <memory>

#include "display/game_display.hpp"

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
};

/// Whether openSU can move the mouse of the games on its Gamescope here.
[[nodiscard]] bool movesGameMouse(bool onGamescope) noexcept;
/// The mouse of the games on the Gamescope stage `stage`; throws std::runtime_error saying why it
/// cannot.
[[nodiscard]] std::unique_ptr<GameMouse> openGameMouse(const display::GameDisplay& stage);

} // namespace opensu::app
