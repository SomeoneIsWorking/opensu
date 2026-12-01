// game_window — what Gamescope's Xwayland says about the game in front: whether it hides its
// cursor, as games that lock the mouse do (the XFixes cursor has no visible pixel), and the size of
// the window Gamescope focuses (`GAMESCOPE_FOCUSED_WINDOW` on the root). Remote play tells the guest
// of the first, which then holds its own pointer and sends motion, and codes no picture larger than
// the second. Linux only; elsewhere opening one throws.
#pragma once

#include <memory>
#include <string>

#include "screen_capture.hpp"

namespace paintedwall::stream {

class GameWindow {
  public:
    /// Watches the X display `x11Display`; throws std::runtime_error when it cannot be opened or
    /// has no XFixes.
    explicit GameWindow(const std::string& x11Display);
    ~GameWindow();
    GameWindow(const GameWindow&) = delete;
    GameWindow& operator=(const GameWindow&) = delete;
    GameWindow(GameWindow&&) = delete;
    GameWindow& operator=(GameWindow&&) = delete;

    /// Whether the cursor shown now is hidden; reads its image only when it changed.
    [[nodiscard]] bool hidesCursor();
    /// The focused window's size, 0 by 0 when Gamescope focuses none.
    [[nodiscard]] PictureSize size();

  private:
    struct Connection;
    std::unique_ptr<Connection> connection_;
};

} // namespace paintedwall::stream
