#include <stdexcept>

#include "game_window.hpp"

namespace paintedwall::stream {

struct GameWindow::Connection {};

GameWindow::GameWindow(const std::string& /*waylandDisplay*/) {
    throw std::runtime_error{"this system cannot watch a game's cursor"};
}

GameWindow::~GameWindow() = default;

bool GameWindow::hidesCursor() {
    return false;
}

PictureSize GameWindow::size() {
    return {};
}

} // namespace paintedwall::stream
