#include "app_entry_controller.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "artwork/game_icon.hpp"
#include "lucent/log.h"

namespace opensu::app {

using library::EntryStart;

void AppEntryController::read() {
    entries_.read();
    starts_.set(entries_.starts());
}

std::optional<std::string> AppEntryController::state(const library::Game& game) const {
    if (!entries_.available()) {
        return std::nullopt;
    }
    if (const std::optional<EntryStart> start = entries_.startOf(game.id)) {
        return *start == EntryStart::Standalone ? "Starts on its own"
                                                : "Opens in " OPENSU_DISPLAY_NAME;
    }
    return game.installed ? std::optional{std::string{}} : std::nullopt;
}

void AppEntryController::open(const library::Game& game) {
    const std::optional<EntryStart> now = entries_.startOf(game.id);
    std::vector<std::string> options;
    std::vector<std::function<void()>> actions;
    std::size_t chosen = std::string::npos;
    const auto offer = [&](std::string label, EntryStart start) {
        if (now == start) {
            chosen = options.size();
        }
        options.push_back(std::move(label));
        actions.emplace_back([this, id = game.id, start] {
            add(id, start);
        });
    };
    if (library::startsStandalone(game)) {
        offer("On its own, without " OPENSU_DISPLAY_NAME, EntryStart::Standalone);
    }
    if (game.installed) {
        offer("In " OPENSU_DISPLAY_NAME, EntryStart::InOpenSu);
    }
    if (now) {
        options.emplace_back("Remove from Applications");
        actions.emplace_back([this, id = game.id] {
            remove(id);
        });
    }
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    // With nothing chosen yet, every option acts.
    const std::size_t shown = chosen == std::string::npos ? options.size() : chosen;
    navigator_.push(
        std::make_unique<gpu2d::ui::ChoiceList>("Start " + game.title, std::move(options), shown,
                                                [actions = std::move(actions)](std::size_t picked) {
                                                    actions.at(picked)();
                                                }));
}

void AppEntryController::add(const std::string& id, EntryStart start) {
    const std::optional<library::Game> game = hooks_.find(id);
    if (!game) {
        return;
    }
    if (const std::string refused = entries_.add(*game, start, artwork::appIcns(*game));
        !refused.empty()) {
        lucent::warn("app-entry", "{}: {}", id, refused);
        hooks_.say("Couldn't add " + game->title + " to Applications. " + refused, true);
    } else {
        hooks_.say(game->title + " is in Applications. " +
                       (start == EntryStart::Standalone ? "It starts on its own."
                                                        : "It opens in " OPENSU_DISPLAY_NAME "."),
                   false);
    }
    starts_.set(entries_.starts());
}

void AppEntryController::uninstalled(const std::string& id) {
    entries_.read();
    if (const std::string refused = entries_.remove(id); !refused.empty()) {
        lucent::warn("app-entry", "{}: {}", id, refused);
    }
    starts_.set(entries_.starts());
}

void AppEntryController::remove(const std::string& id) {
    if (const std::string refused = entries_.remove(id); !refused.empty()) {
        lucent::warn("app-entry", "{}: {}", id, refused);
        hooks_.say("Couldn't remove it from Applications. " + refused, true);
    } else {
        hooks_.say("Removed from Applications.", false);
    }
    starts_.set(entries_.starts());
}

} // namespace opensu::app
