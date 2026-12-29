// library_query — the one owner of what the player sees of the library: the search text, the
// filters, the sort and the hidden games, applied to the catalog before any shelf is built from
// it. Home, Library, a folder and All games all take their games from here, so a rule is written
// once. The filters and the sort are openSU's own; iiSU has none of them.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "game.hpp"
#include "game_filter.hpp"
#include "shelf.hpp"

namespace opensu::library {

/// How games are ordered. `Recent` is the catalog's own order: the latest played, then by title.
enum class SortKey : std::uint8_t {
    Recent,
    Name,
    Store,
};

inline constexpr std::array allSortKeys{SortKey::Recent, SortKey::Name, SortKey::Store};

/// The sort as the settings file spells it: "recent", "name", "store".
[[nodiscard]] std::string_view key(SortKey sort) noexcept;
[[nodiscard]] std::optional<SortKey> sortKeyOf(std::string_view key) noexcept;
/// The sort as the player reads it.
[[nodiscard]] std::string_view label(SortKey sort) noexcept;

/// What narrows and orders the library.
struct ViewOptions {
    SortKey sort{SortKey::Recent};
    /// Installed games before the others, whatever the sort.
    bool installedFirst{true};
    /// Only the games it holds.
    GameFilter filter{};
    /// Games whose title holds this text, best match first; empty for no search.
    std::string search;
    /// The pages shown without their folders.
    FlatPages flat{};
    /// Running games and favourites before the others, whatever the sort.
    bool banded{true};

    bool operator==(const ViewOptions&) const = default;
};

/// The games the player hid, by `choiceKey`. A store game is hidden as a title, so every store's
/// copy goes with it; a ROM is hidden by itself.
class HiddenGames {
  public:
    HiddenGames() = default;
    explicit HiddenGames(std::vector<std::string> keys);

    [[nodiscard]] bool contains(const Game& game) const;
    /// Hides or shows `game`.
    void set(const Game& game, bool hidden);
    /// The keys, sorted, as the settings file keeps them.
    [[nodiscard]] const std::vector<std::string>& keys() const noexcept {
        return keys_;
    }

    bool operator==(const HiddenGames&) const = default;

  private:
    std::vector<std::string> keys_;
};

/// What the library offers to filter by: each store present, paired device and system with
/// ROMs, in Library's order; and the tags of `tagNames` its games carry.
[[nodiscard]] FilterChoices filterChoices(const std::vector<Game>& games,
                                          const std::vector<SourceStatus>& sources,
                                          const std::map<std::uint32_t, std::string>& tagNames);

/// The games `filter` holds, each counted once whatever its copies, favourites being those of
/// `folders`; the hidden ones only when it asks for them.
[[nodiscard]] std::size_t countHeld(const std::vector<Game>& games, const GameFilter& filter,
                                    const HiddenGames& hidden, const PlayerFolders& folders);

/// Whether anything but the sort narrows the library.
[[nodiscard]] bool narrowing(const ViewOptions& options) noexcept;

/// The catalog as the options and the hidden games leave it, in the sort's order: of a game the
/// filter holds, the versions that are where and from what it asks for. The text search is not
/// applied here: it ranks, which a filter does not.
struct LibraryView {
    std::vector<Game> games;
    /// The stores the store filter leaves out are `Absent`, so Library shows no launcher for them.
    std::vector<SourceStatus> sources;
    /// The add tiles Library shows.
    std::vector<AddTile> adds;
};

[[nodiscard]] LibraryView applyOptions(const std::vector<Game>& games,
                                       const std::vector<SourceStatus>& sources,
                                       const ViewOptions& options, const HiddenGames& hidden,
                                       const PlayerFolders& folders);

/// What a search for `text` finds in `view`: the folders (the player's at any depth among them) and
/// the games whose names hold it, those that begin with it first, then those with a word that does,
/// then the rest, then the games a program of that name runs (`own::programOf`); each group in the
/// view's order, folders before games.
[[nodiscard]] std::vector<ShelfItem>
searchShelf(const LibraryView& view, const PlayerFolders& folders, std::string_view text);

/// What a result is, for its line in the search panel: the stores a game is owned in, a ROM's
/// system, or "Console", "Store", "Folder" or "Library" for a folder.
[[nodiscard]] std::string describeResult(const ShelfItem& item);

/// The games running now, by game id: this openSU's own, and those a paired openSU runs (plan
/// 308's listing fills `paired`). They lead every list, and Home shows them first whatever would
/// keep them off it.
struct RunningGames {
    std::vector<std::string> here{};
    std::vector<std::string> paired{};

    /// Whether any of a title's `versions` runs.
    [[nodiscard]] bool any(std::span<const Game* const> versions) const;

    bool operator==(const RunningGames&) const = default;
};

/// Where a game stands in every list: running games first, then the favourites (the built-in
/// Favourites folder), then the rest; the list's own order holds within each band. With
/// `ViewOptions::installedFirst` a browsed shelf's games not installed follow all the others, in
/// the same bands; a search keeps its ranking.
enum class Band : std::uint8_t { Running, Favourite, Rest };

/// Whether the shelf's tiles stand for themselves and not their game's preferred version: a
/// console's ROMs, the player's own games or another openSU's, as the open folder, or the
/// store filter while a search or Home is shown.
[[nodiscard]] bool keepsOwnCopy(const ShelfBrowser& browser, const ViewOptions& options);

/// The shelf the grid shows: the search's results when there is a search, else the browser's
/// shelf of the narrowed library, Home's as `home` makes it, with the player's `folders`, each game
/// as its title's top copy
/// (`TitleCopies` over all of `games`, so a filter never changes which copy that is). Its game
/// tiles are in bands (`Band`), the other tiles where they were; on Home each `running` game's tile
/// comes first.
[[nodiscard]] std::vector<ShelfItem>
visibleShelf(ShelfBrowser& browser, const std::vector<Game>& games,
             const std::vector<SourceStatus>& sources, const std::vector<AddTile>& adds,
             const ViewOptions& options, const HiddenGames& hidden, const HomeChoices& home,
             const PlayerFolders& folders, const RunningGames& running);

} // namespace opensu::library
