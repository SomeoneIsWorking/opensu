#include <stdexcept>

#include "game_typing.hpp"

namespace paintedwall::app {

bool typesIntoGames(bool /*onGamescope*/, const EmbedSocket& /*embed*/) noexcept {
    return false;
}

std::unique_ptr<GameTyping> openGameTyping(const display::GameDisplay& /*stage*/,
                                           EmbedSocket& /*embed*/) {
    throw std::runtime_error{"Painted Wall cannot type into games on this system"};
}

} // namespace paintedwall::app
