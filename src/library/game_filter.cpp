#include "game_filter.hpp"

#include <algorithm>
#include <charconv>
#include <memory>
#include <system_error>

#include "rom_systems.hpp"
#include "source.hpp"
#include "store_builds.hpp"

namespace opensu::library {
namespace {

constexpr std::string_view favouriteSpelling = "favourite";
constexpr std::string_view tagPrefix = "tag:";
constexpr std::string_view sourcePrefix = "source:";
constexpr std::string_view launcherPrefix = "launcher:";

std::string_view spellingOf(Where where) noexcept {
    switch (where) {
    case Where::Anywhere:
        return "";
    case Where::Here:
        return "installed";
    case Where::Elsewhere:
        return "elsewhere";
    case Where::Nowhere:
        return "not-installed";
    }
    return "";
}

/// Reads one part of a spelling into `filter`; false when it is not known.
bool readPart(std::string_view part, GameFilter& filter) {
    if (part == favouriteSpelling) {
        filter.favourites = true;
        return true;
    }
    if (part.starts_with(tagPrefix)) {
        const std::string_view digits = part.substr(tagPrefix.size());
        const char* const end = std::to_address(digits.end());
        const auto [read, failure] =
            std::from_chars(std::to_address(digits.begin()), end, filter.tag);
        return failure == std::errc{} && read == end && filter.tag != 0;
    }
    const auto where = std::ranges::find(allWheres, part, spellingOf);
    if (part.empty() || where == allWheres.end()) {
        return false;
    }
    filter.where = *where;
    return true;
}

} // namespace

std::string_view label(Where where) noexcept {
    switch (where) {
    case Where::Anywhere:
        return "Anywhere";
    case Where::Here:
        return "Installed on this device";
    case Where::Elsewhere:
        return "On another device";
    case Where::Nowhere:
        return "Not installed";
    }
    return "Anywhere";
}

bool GameFilter::holdsVersion(const GameFacts& game, const VersionFacts& version) const {
    if (!source.empty() && std::ranges::find(version.sources, source) == version.sources.end()) {
        return false;
    }
    const auto installedHere = [](const VersionFacts& each) {
        return each.installed && each.here;
    };
    switch (where) {
    case Where::Anywhere:
        return true;
    case Where::Here:
        return installedHere(version);
    case Where::Elsewhere:
        return version.installed && !version.here &&
               std::ranges::none_of(game.versions, installedHere);
    case Where::Nowhere:
        return std::ranges::none_of(game.versions, &VersionFacts::installed);
    }
    return true;
}

bool GameFilter::holds(const GameFacts& game, bool favourite) const {
    if (favourites && !favourite) {
        return false;
    }
    if (tag != 0 && std::ranges::find(game.tags, tag) == game.tags.end()) {
        return false;
    }
    return (where == Where::Anywhere && source.empty()) ||
           std::ranges::any_of(game.versions, [&](const VersionFacts& version) {
               return holdsVersion(game, version);
           });
}

std::string spelling(const GameFilter& filter) {
    std::string out;
    const auto add = [&out](std::string_view part) {
        if (!part.empty()) {
            out += out.empty() ? "" : ",";
            out += part;
        }
    };
    add(spellingOf(filter.where));
    if (filter.favourites) {
        add(favouriteSpelling);
    }
    if (filter.tag != 0) {
        add(std::string{tagPrefix} + std::to_string(filter.tag));
    }
    // Last, as a key may hold anything.
    if (!filter.source.empty()) {
        add(std::string{sourcePrefix} + filter.source);
    }
    return out;
}

std::optional<GameFilter> gameFilterOf(std::string_view text) {
    GameFilter filter;
    while (!text.empty()) {
        if (text.starts_with(sourcePrefix)) {
            filter.source = text.substr(sourcePrefix.size());
            return filter.source.empty() ? std::nullopt : std::optional{filter};
        }
        const std::size_t comma = text.find(',');
        if (!readPart(text.substr(0, comma), filter)) {
            return std::nullopt;
        }
        text = comma == std::string_view::npos ? std::string_view{} : text.substr(comma + 1);
    }
    return filter;
}

std::string sourceName(std::string_view key, const FilterChoices& choices) {
    const auto listed = std::ranges::find(choices.sources, key, &SourceChoice::key);
    if (listed != choices.sources.end()) {
        return listed->label;
    }
    if (!key.starts_with(launcherPrefix)) {
        return roms::systemLabel(key);
    }
    const std::string_view launcher = key.substr(launcherPrefix.size());
    if (launcher.starts_with(Source::Remote.info().key)) {
        return "Another device";
    }
    if (launcher.starts_with(Source::Own.info().key)) {
        return std::string{launcher.ends_with(":windows") ? "Windows" : ownSystemName};
    }
    const std::optional<Source> source = sourceOfKey(launcher);
    return std::string{source ? source->info().label : launcher};
}

std::string tagName(std::uint32_t tag, const FilterChoices& choices) {
    const auto listed = std::ranges::find(choices.tags, tag, &TagCount::tag);
    return listed == choices.tags.end() ? "Tag " + std::to_string(tag) : listed->name;
}

std::string words(const GameFilter& filter, const FilterChoices& choices) {
    std::string out;
    const auto add = [&out](std::string_view part) {
        out += out.empty() ? "" : " \xC2\xB7 ";
        out += part;
    };
    if (filter.where != Where::Anywhere) {
        add(label(filter.where));
    }
    if (!filter.source.empty()) {
        add(sourceName(filter.source, choices));
    }
    if (filter.tag != 0) {
        add(tagName(filter.tag, choices));
    }
    if (filter.favourites) {
        add("Favourites");
    }
    if (filter.hidden) {
        add("Hidden");
    }
    return out;
}

} // namespace opensu::library
