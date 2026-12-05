#include "game_window.hpp"

#include "session/gamescope_windows.hpp"

namespace paintedwall::stream {

struct GameWindow::Connection {
    explicit Connection(const std::string& display) : windows{display} {
    }

    session::GamescopeWindows windows;
};

GameWindow::GameWindow(const std::string& waylandDisplay)
    : connection_{std::make_unique<Connection>(waylandDisplay)} {
}

GameWindow::~GameWindow() = default;

bool GameWindow::hidesCursor() {
    return connection_->windows.cursorEmpty();
}

PictureSize GameWindow::size() {
    const auto [width, height] = connection_->windows.focusedSize();
    return {.width = static_cast<int>(width), .height = static_cast<int>(height)};
}

} // namespace paintedwall::stream
