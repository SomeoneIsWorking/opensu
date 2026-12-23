#include "game_window.hpp"

#include "session/gamescope_windows.hpp"

namespace opensu::stream {

struct GameWindow::Connection {
    explicit Connection(const display::GameDisplaySource& display) : windows{display} {
    }

    session::GamescopeWindows windows;
};

GameWindow::GameWindow(const display::GameDisplaySource& display)
    : connection_{std::make_unique<Connection>(display)} {
}

GameWindow::~GameWindow() = default;

bool GameWindow::hidesCursor() {
    return connection_->windows.cursorEmpty();
}

PictureSize GameWindow::size() {
    const auto [width, height] = connection_->windows.focusedSize();
    return {.width = static_cast<int>(width), .height = static_cast<int>(height)};
}

} // namespace opensu::stream
