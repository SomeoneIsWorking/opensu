#include "split_words.hpp"

#include <utility>
#include <variant>

#include "library/text_fold.hpp"

#include "game_details.hpp"

namespace opensu::ui {
namespace {

using Kind = HomeStyle::Press::Kind;
using Tone = ShowcaseFact::Tone;

constexpr const char* noLetter = "#";

} // namespace

std::vector<ShowcaseControl> splitButtons(const Tile* tile, const GamePageFacts& facts) {
    if (tile == nullptr) {
        return {};
    }
    if (std::holds_alternative<library::AddTile>(tile->item)) {
        return {{.press = {Kind::Tile}, .label = "Add", .icon = Icon::QuickPlus, .primary = true}};
    }
    const auto* game = std::get_if<library::Game>(&tile->item);
    if (game == nullptr) {
        std::vector<ShowcaseControl> out{{.press = {Kind::Tile}, .label = "Open", .primary = true}};
        if (library::folderOf(tile->item)) {
            out.push_back({.press = {Kind::Menu}, .label = {}, .lines = true});
        }
        return out;
    }
    std::vector<ShowcaseControl> out{
        {.press = {Kind::Play},
         .label = launchVerb(*game),
         .icon = game->installed || game->source == library::Source::Remote ? Icon::QuickPlay
                                                                            : Icon::Downloads,
         .primary = true}};
    if (facts.settings) {
        out.push_back({.press = {Kind::GameSettings}, .label = "Settings"});
    } else {
        out.push_back({.press = {Kind::Details}, .label = "Details"});
    }
    out.push_back({.press = {Kind::Favourite}, .label = {}, .icon = Icon::QuickStar});
    return out;
}

std::vector<ShowcaseFact> splitFacts(const Tile& tile) {
    std::vector<ShowcaseFact> out;
    const auto* game = std::get_if<library::Game>(&tile.item);
    if (game == nullptr) {
        if (!tile.caption.empty()) {
            out.push_back({.text = tile.caption});
        }
        return out;
    }
    if (!game->developer.empty()) {
        out.push_back({.text = game->developer});
    }
    if (game->releaseYear != 0) {
        out.push_back({.text = std::to_string(game->releaseYear)});
    }
    out.push_back({.text = badgeOf(*game)});
    if (game->seats.suspended) {
        out.push_back({.text = "Suspended", .tone = Tone::Notice});
    } else if (library::runsOnItsHost(*game)) {
        out.push_back({.text = "Playing now", .tone = Tone::Notice});
    } else if (game->installed && (game->updateAvailable || game->updateOnCopy)) {
        out.push_back({.text = "Update available", .tone = Tone::Notice});
    }
    return out;
}

std::vector<PageStat> splitStats(const Tile& tile, const GamePageFacts& facts,
                                 std::chrono::system_clock::time_point now) {
    std::vector<PageStat> out;
    const auto* game = std::get_if<library::Game>(&tile.item);
    if (game == nullptr) {
        return out;
    }
    out.push_back({"Last played", lastPlayedText(game->lastPlayed, now)});
    if (game->playtimeMinutes > 0) {
        out.push_back({"Play time", playTimeText(game->playtimeMinutes)});
    }
    if (facts.size) {
        out.push_back({"Size", *facts.size});
    }
    if (facts.saves) {
        out.push_back({"Saves", *facts.saves});
    }
    return out;
}

std::vector<std::string> splitLetters(const std::vector<Tile>& tiles) {
    std::vector<std::string> out;
    out.reserve(tiles.size());
    for (const Tile& tile : tiles) {
        const auto* game = std::get_if<library::Game>(&tile.item);
        if (game == nullptr) {
            out.emplace_back();
            continue;
        }
        const std::string folded = library::foldText(game->title);
        const bool letter = !folded.empty() && folded.front() >= 'a' && folded.front() <= 'z';
        out.push_back(letter ? std::string(1, static_cast<char>(folded.front() - 'a' + 'A'))
                             : std::string{noLetter});
    }
    return out;
}

std::size_t letterJump(const std::vector<std::string>& letters, std::size_t from, int by) {
    if (from >= letters.size()) {
        return from;
    }
    const auto startOf = [&letters](std::size_t at) {
        while (at > 0 && letters[at - 1] == letters[at]) {
            --at;
        }
        return at;
    };
    if (by < 0) {
        const std::size_t start = startOf(from);
        return start < from || start == 0 ? start : startOf(start - 1);
    }
    for (std::size_t at = from + 1; at < letters.size(); ++at) {
        if (letters[at] != letters[from]) {
            return at;
        }
    }
    return from;
}

} // namespace opensu::ui
