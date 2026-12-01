// game_window — whether the game in front hides its cursor, as games that lock the mouse do: the
// cursor Gamescope's Xwayland shows (XFixes) has no visible pixel. Remote play tells the guest,
// which then holds its own pointer and sends motion. Linux only; elsewhere opening one throws.
#pragma once

#include <memory>
#include <string>

namespace paintedwall::stream {

class GameWindow {
  public:
    /// Watches the cursor of the X display `x11Display`; throws std::runtime_error when it cannot
    /// be opened or has no XFixes.
    explicit GameWindow(const std::string& x11Display);
    ~GameWindow();
    GameWindow(const GameWindow&) = delete;
    GameWindow& operator=(const GameWindow&) = delete;
    GameWindow(GameWindow&&) = delete;
    GameWindow& operator=(GameWindow&&) = delete;

    /// Whether the cursor shown now is hidden; reads its image only when it changed.
    [[nodiscard]] bool hidesCursor();

  private:
    struct Connection;
    std::unique_ptr<Connection> connection_;
};

} // namespace paintedwall::stream
