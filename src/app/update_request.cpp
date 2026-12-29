#include "update_request.hpp"

#include <cstddef>

#include "library/game_builds.hpp"
#include "ui/message_text.hpp"

namespace opensu::app {

void UpdateRequest::request(const library::Game& game) {
    if (hooks_.underWay(game)) {
        hooks_.openDownloads(game);
        return;
    }
    if (const std::string refused = hooks_.start(game); !refused.empty()) {
        hooks_.say("Couldn't update " + library::buildTitle(game) + ". " + ui::sentence(refused),
                   true);
        return;
    }
    hooks_.say("Updating " + library::buildTitle(game) + ".", false);
}

void UpdateRequest::requestAll(const std::vector<library::Game>& games) {
    std::size_t asked = 0;
    for (const library::Game& game : games) {
        if (!hooks_.underWay(game)) {
            if (const std::string refused = hooks_.start(game); !refused.empty()) {
                hooks_.say("Couldn't update " + library::buildTitle(game) + ". " +
                               ui::sentence(refused),
                           true);
                continue;
            }
        }
        ++asked;
    }
    if (asked > 0) {
        hooks_.say(asked == 1 ? std::string{"Updating 1 game."}
                              : "Updating " + std::to_string(asked) + " games, one after another.",
                   false);
    }
}

void UpdateRequest::verify(const library::Game& game) {
    if (!hooks_.verify) {
        return;
    }
    if (hooks_.underWay(game)) {
        hooks_.openDownloads(game);
        return;
    }
    if (const std::string refused = hooks_.verify(game); !refused.empty()) {
        hooks_.say("Couldn't check " + library::buildTitle(game) + "'s files. " +
                       ui::sentence(refused),
                   true);
        return;
    }
    hooks_.say("Checking " + library::buildTitle(game) + "'s files.", false);
}

} // namespace opensu::app
