#include <stdexcept>

#include "game_sound.hpp"

namespace paintedwall::stream {

class GameSound::Sink {};

// NOLINTNEXTLINE(performance-unnecessary-value-param): the PipeWire backend moves it
GameSound::GameSound(Setup /*setup*/) {
    throw std::runtime_error{"this system cannot capture a game's sound"};
}

GameSound::~GameSound() = default;

// NOLINTNEXTLINE(performance-unnecessary-value-param): the PipeWire backend moves it
void GameSound::adopt(std::vector<std::int32_t> /*processes*/) {
}

std::vector<std::string> GameSound::environment() const {
    return {};
}

} // namespace paintedwall::stream
