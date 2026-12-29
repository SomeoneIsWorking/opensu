#include "uninstall_prompt.hpp"

#include "library/game_builds.hpp"
#include "ui/message_text.hpp"

namespace opensu::app {

std::optional<std::string> UninstallPrompt::removal(const library::Game& game) {
    Removal plan = hooks_.plan(game);
    if (!plan.refusal.empty()) {
        hooks_.say("Couldn't uninstall " + library::buildTitle(game) + ". " +
                       ui::sentence(plan.refusal),
                   true);
        return std::nullopt;
    }
    return std::move(plan.what);
}

std::string UninstallPrompt::question(const library::Game& game) {
    if (library::hasTwoBuilds(game)) {
        return "Uninstall the " + library::systemOf(game) + " build of " + game.title +
               (game.severalStores ? " from " + std::string{library::label(game.source)} : "") +
               "?";
    }
    return game.severalStores ? "Uninstall the " + std::string{library::label(game.source)} +
                                    " copy of " + game.title + "?"
                              : "Uninstall " + game.title + "?";
}

void UninstallPrompt::start(const library::Game& game) {
    if (const std::string refused = hooks_.start(game); !refused.empty()) {
        hooks_.say("Couldn't uninstall " + library::buildTitle(game) + ". " + ui::sentence(refused),
                   true);
        return;
    }
    hooks_.say("Uninstalling " + library::buildTitle(game) + ".", false);
}

} // namespace opensu::app
