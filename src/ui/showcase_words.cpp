#include "showcase_words.hpp"

#include <variant>

#include "lucent/text.h"

#include "game_details.hpp"

namespace opensu::ui {
namespace {

using Kind = HomeStyle::Press::Kind;

/// "2 days ago" as "Played 2 days ago"; "Never played" as it is.
std::string playedText(const library::Game& game, std::chrono::system_clock::time_point now) {
    std::string when = lastPlayedText(game.lastPlayed, now);
    if (!game.lastPlayed) {
        return when;
    }
    if (when.front() >= 'A' && when.front() <= 'Z') {
        when.front() = static_cast<char>(when.front() - 'A' + 'a');
    }
    return "Played " + when;
}

} // namespace

std::string playTimeText(int minutes) {
    return minutes < 60 ? minutesText(minutes)
                        : lucent::text::counted(static_cast<std::size_t>(minutes / 60), "hour");
}

std::vector<ShowcaseControl> showcaseSections(const std::vector<DockTab>& tabs,
                                              const HomeStyle::Touch& touch) {
    std::vector<ShowcaseControl> out;
    if (touch.touching && touch.back) {
        out.push_back({.press = {Kind::Back}, .label = {}, .icon = Icon::Back});
    }
    for (const DockTab& tab : tabs) {
        out.push_back({.press = {Kind::Tab, tab.tab}, .label = tab.label});
    }
    out.push_back({.press = {Kind::Settings}, .label = "Settings"});
    if (touch.touching) {
        out.push_back({.press = {Kind::Search}, .label = {}, .icon = Icon::Search});
        out.push_back({.press = {Kind::Guide}, .label = {}, .lines = true});
    }
    return out;
}

std::vector<ShowcaseControl> showcaseButtons(const Tile* tile) {
    if (tile == nullptr) {
        return {};
    }
    const ShowcaseControl menu{.press = {Kind::Menu}, .label = {}, .lines = true};
    if (const auto* game = std::get_if<library::Game>(&tile->item)) {
        return {{.press = {Kind::Play},
                 .label = launchVerb(*game),
                 .icon = game->installed || game->source == library::Source::Remote
                             ? Icon::QuickPlay
                             : Icon::Downloads,
                 .primary = true},
                {.press = {Kind::Details}, .label = "Details"},
                menu};
    }
    if (std::holds_alternative<library::AddTile>(tile->item)) {
        return {{.press = {Kind::Tile}, .label = "Add", .icon = Icon::QuickPlus, .primary = true}};
    }
    std::vector<ShowcaseControl> out{{.press = {Kind::Tile}, .label = "Open", .primary = true}};
    if (library::folderOf(tile->item)) {
        out.push_back(menu);
    }
    return out;
}

std::vector<ShowcaseFact> showcaseFacts(const Tile& tile,
                                        std::chrono::system_clock::time_point now) {
    using Tone = ShowcaseFact::Tone;
    const auto* game = std::get_if<library::Game>(&tile.item);
    if (game == nullptr) {
        return tile.caption.empty() ? std::vector<ShowcaseFact>{}
                                    : std::vector<ShowcaseFact>{{.text = tile.caption}};
    }
    std::vector<ShowcaseFact> out;
    if (library::runsOnItsHost(*game)) {
        out.push_back({.text = "Playing now", .tone = Tone::Notice});
    } else {
        out.push_back({.text = playedText(*game, now)});
    }
    if (game->playtimeMinutes > 0) {
        out.push_back({.text = playTimeText(game->playtimeMinutes)});
    }
    out.push_back({.text = badgeOf(*game)});
    if (game->favourite) {
        out.push_back({.text = "Favourite", .tone = Tone::Favourite});
    }
    if (!game->installed && game->source != library::Source::Remote) {
        out.push_back({.text = "Not installed", .tone = Tone::Notice});
    } else if (game->updateAvailable || game->updateOnCopy) {
        out.push_back({.text = "Update available", .tone = Tone::Notice});
    }
    return out;
}

} // namespace opensu::ui
