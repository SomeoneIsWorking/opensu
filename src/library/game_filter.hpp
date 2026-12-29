// game_filter — the one list of filters: where a game is installed, its store or console, its tag,
// favourites, and the hidden games. The shelf and a folder that fills itself each hold one; its
// values, what it matches, its spelling in the settings file and its words are all here.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::library {

/// Where a game is installed.
enum class Where : std::uint8_t {
    Anywhere,
    /// On this device.
    Here,
    /// On a paired openSU's device and not on this one.
    Elsewhere,
    /// On no device.
    Nowhere,
};

inline constexpr std::array allWheres{Where::Anywhere, Where::Here, Where::Elsewhere,
                                      Where::Nowhere};

/// The place as the player reads it.
[[nodiscard]] std::string_view label(Where where) noexcept;

/// One version of a game as a filter sees it.
struct VersionFacts {
    /// The folder keys it is listed under: its store or console, and the device it is on when that
    /// is another.
    std::vector<std::string> sources{};
    bool installed{false};
    /// Whether it is on this device and not another openSU's.
    bool here{true};

    bool operator==(const VersionFacts&) const = default;
};

/// A game as a filter sees it.
struct GameFacts {
    std::vector<VersionFacts> versions{};
    std::vector<std::uint32_t> tags{};
    /// Whether a store marks it favourite (`Game::favourite`).
    bool favourite{false};

    bool operator==(const GameFacts&) const = default;
};

/// What a game has to be; everything set has to hold.
struct GameFilter {
    Where where{Where::Anywhere};
    /// A store, console or device by its folder key ("launcher:steam", "gc"); empty for all.
    std::string source{};
    /// A store tag (`Game::tags`); 0 for any.
    std::uint32_t tag{0};
    bool favourites{false};
    /// Only the games the player hid. The shelf's alone: `holds` does not read it, no folder has it
    /// and no file keeps it.
    bool hidden{false};

    /// Whether anything is set.
    [[nodiscard]] bool any() const noexcept {
        return choosesGames() || hidden;
    }
    /// Whether anything but `hidden` is set.
    [[nodiscard]] bool choosesGames() const noexcept {
        return where != Where::Anywhere || !source.empty() || tag != 0 || favourites;
    }
    /// Whether `game`, a favourite of the player's when `favourite`, is one.
    [[nodiscard]] bool holds(const GameFacts& game, bool favourite) const;
    /// Whether `version`, one of `game`'s, is where and from what the filter asks for.
    [[nodiscard]] bool holdsVersion(const GameFacts& game, const VersionFacts& version) const;

    bool operator==(const GameFilter&) const = default;
};

/// The filter as files keep it, its parts joined by commas: "installed", "elsewhere" or
/// "not-installed", "favourite", "tag:<id>", "source:<folder key>"; empty for none.
[[nodiscard]] std::string spelling(const GameFilter& filter);
/// The filter `text` spells; nothing when a part of it is not known.
[[nodiscard]] std::optional<GameFilter> gameFilterOf(std::string_view text);

/// One entry of the store filter.
struct SourceChoice {
    /// The folder key.
    std::string key;
    std::string label;

    bool operator==(const SourceChoice&) const = default;
};

/// A store tag the library's games carry.
struct TagCount {
    std::uint32_t tag{0};
    std::string name;
    /// The games carrying it, each counted once whatever its copies.
    std::size_t games{0};

    bool operator==(const TagCount&) const = default;
};

/// What the library offers to filter by.
struct FilterChoices {
    /// In Library's order.
    std::vector<SourceChoice> sources{};
    /// The most carried first.
    std::vector<TagCount> tags{};

    bool operator==(const FilterChoices&) const = default;
};

/// The store, console or device `key` names, also when the library lists it no more.
[[nodiscard]] std::string sourceName(std::string_view key, const FilterChoices& choices);
/// The tag's name, also when no game carries it now.
[[nodiscard]] std::string tagName(std::uint32_t tag, const FilterChoices& choices);
/// The filter as the player reads it: "Installed on this device · Steam"; empty for none.
[[nodiscard]] std::string words(const GameFilter& filter, const FilterChoices& choices);

} // namespace opensu::library
