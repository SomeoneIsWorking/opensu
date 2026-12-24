#include <stdexcept>

#include "game_streams.hpp"

namespace opensu::stream {

class GameStreams::Streams {};

GameStreams::GameStreams() {
    throw std::runtime_error{"there is no PipeWire on this system"};
}

GameStreams::~GameStreams() = default;

std::vector<std::int32_t> GameStreams::playing() const {
    return {};
}

// NOLINTNEXTLINE(performance-unnecessary-value-param): the PipeWire backend keeps it
void GameStreams::play(std::vector<GameVoice> /*voices*/) {
}

bool GameStreams::supported() noexcept {
    return false;
}

} // namespace opensu::stream
