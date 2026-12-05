// game_window — what Gamescope says about the game in front, through the fork's gamescope_windows
// (`session::GamescopeWindows`): whether it hides its cursor, as games that lock the mouse do (the
// cursor has no visible pixel), and the size of the window Gamescope focuses. Remote play tells the
// guest of the first, which then holds its own pointer and sends motion, and codes no picture
// larger than the second. Linux only; elsewhere opening one throws.
#pragma once

#include <memory>
#include <string>

#include "screen_capture.hpp"

namespace paintedwall::stream {

class GameWindow {
  public:
    /// Watches the Gamescope Wayland display `waylandDisplay`; throws std::runtime_error when it
    /// cannot be opened.
    explicit GameWindow(const std::string& waylandDisplay);
    ~GameWindow();
    GameWindow(const GameWindow&) = delete;
    GameWindow& operator=(const GameWindow&) = delete;
    GameWindow(GameWindow&&) = delete;
    GameWindow& operator=(GameWindow&&) = delete;

    /// Whether the cursor shown now is hidden.
    [[nodiscard]] bool hidesCursor();
    /// The focused window's size, 0 by 0 when Gamescope focuses none.
    [[nodiscard]] PictureSize size();

  private:
    struct Connection;
    std::unique_ptr<Connection> connection_;
};

} // namespace paintedwall::stream
