#include <stdexcept>

#include "game_mouse.hpp"

namespace opensu::app {

bool movesGameMouse(bool /*onGamescope*/) noexcept {
    return false;
}

std::unique_ptr<GameMouse> openGameMouse(const display::GameDisplay& /*stage*/) {
    throw std::runtime_error{"the gyro mouse needs Gamescope"};
}

} // namespace opensu::app
