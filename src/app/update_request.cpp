#include "update_request.hpp"

namespace opensu::app {

void UpdateRequest::request(const library::Game& game) {
    if (const std::string refused = hooks_.start(game); !refused.empty()) {
        hooks_.say("cannot update " + game.title + ": " + refused, true);
        return;
    }
    hooks_.say("updating " + game.title, false);
}

void UpdateRequest::verify(const library::Game& game) {
    if (!hooks_.verify) {
        return;
    }
    if (const std::string refused = hooks_.verify(game); !refused.empty()) {
        hooks_.say("cannot verify " + game.title + ": " + refused, true);
        return;
    }
    hooks_.say("verifying " + game.title + "'s files", false);
}

} // namespace opensu::app
