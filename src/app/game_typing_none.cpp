#include <stdexcept>

#include "game_typing.hpp"

namespace opensu::app {

bool typesIntoGames(bool /*onGamescope*/, const EmbedSocket& /*embed*/) noexcept {
    return false;
}

std::unique_ptr<GameTyping> openGameTyping(const display::GameDisplaySource& /*stage*/,
                                           EmbedSocket& /*embed*/) {
    throw std::runtime_error{OPENSU_DISPLAY_NAME " cannot type into games on this system"};
}

} // namespace opensu::app
