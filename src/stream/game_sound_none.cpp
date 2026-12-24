#include <stdexcept>

#include "game_sound.hpp"

namespace opensu::stream {

class GameSound::Sink {};

void GameSound::adopt(const std::function<bool(std::int32_t)>& /*owns*/) {};
}

GameSound::~GameSound() = default;

// NOLINTNEXTLINE(performance-unnecessary-value-param): the PipeWire backend moves it
void GameSound::adopt(std::vector<std::int32_t> /*processes*/) {
}

std::vector<std::string> GameSound::environment() const {
    return {};
}

} // namespace opensu::stream
