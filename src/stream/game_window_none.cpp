#include <stdexcept>

#include "game_window.hpp"

namespace opensu::stream {

struct GameWindow::Connection {};

GameWindow::GameWindow(const display::GameDisplaySource& /*display*/) {
    throw std::runtime_error{"this system cannot watch a game's cursor"};
}

GameWindow::~GameWindow() = default;

bool GameWindow::hidesCursor() {
    return false;
}

PictureSize GameWindow::size() {
    return {};
}

} // namespace opensu::stream
