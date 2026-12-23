#include <stdexcept>

#include "game_mouse.hpp"

namespace opensu::app {

bool movesGameMouse(bool /*onGamescope*/) noexcept {
    return false;
}

std::unique_ptr<GameMouse> openGameMouse(const display::GameDisplaySource& /*stage*/) {
    throw std::runtime_error{"a game's mouse is moved through Gamescope"};
}

} // namespace opensu::app
