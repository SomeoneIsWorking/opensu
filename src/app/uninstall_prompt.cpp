#include "uninstall_prompt.hpp"

#include "ui/message_text.hpp"

namespace opensu::app {

std::optional<std::string> UninstallPrompt::removal(const library::Game& game) {
    Removal plan = hooks_.plan(game);
    if (!plan.refusal.empty()) {
        hooks_.say("Couldn't uninstall " + game.title + ". " + ui::sentence(plan.refusal), true);
        return std::nullopt;
    }
    return std::move(plan.what);
}

std::string UninstallPrompt::question(const library::Game& game) {
    return game.severalStores ? "Uninstall the " + std::string{library::label(game.source)} +
                                    " copy of " + game.title + "?"
                              : "Uninstall " + game.title + "?";
}

void UninstallPrompt::start(const library::Game& game) {
    if (const std::string refused = hooks_.start(game); !refused.empty()) {
        hooks_.say("Couldn't uninstall " + game.title + ". " + ui::sentence(refused), true);
        return;
    }
    hooks_.say("Uninstalling " + game.title + ".", false);
}

} // namespace opensu::app
