#include <stdexcept>

#include "game_cursor.hpp"

namespace paintedwall::stream {

struct GameCursor::Connection {};

GameCursor::GameCursor(const std::string& /*x11Display*/) {
    throw std::runtime_error{"this system cannot watch a game's cursor"};
}

GameCursor::~GameCursor() = default;

bool GameCursor::hidden() {
    return false;
}

} // namespace paintedwall::stream
