// shelf_rows — the shelf as rows one under the other, for a home style that shows it so: Home as
// Continue playing, Favourites, then a row per folder, store and console; any other page as what it
// holds, by kind.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "library_query.hpp"
#include "shelf.hpp"

namespace opensu::library {

/// The longest a row of Home gets; a folder with more ends in its own tile, which opens it.
inline constexpr std::size_t homeRowTiles = 24;

/// One row's place in the flat list of `RowedShelf::items`, in order.
struct ShelfRow {
    /// Names the row across an update: "recent", a folder's `key`, "games".
    std::string id;
    std::string title;
    std::size_t count{0};
    /// Whether it goes on in further lines rather than off the screen.
    bool wraps{false};

    bool operator==(const ShelfRow&) const = default;
};

struct RowedShelf {
    std::vector<ShelfItem> items;
    std::vector<ShelfRow> rows;
};

/// What `visibleShelf` shows, in rows. On Home a game can stand in several; one the player took off
/// Home stands in none, nor does a console they took off. A game's `favourite` says whether the
/// Favourites folder holds it.
[[nodiscard]] RowedShelf visibleRows(ShelfBrowser& browser, const std::vector<Game>& games,
                                     const std::vector<SourceStatus>& sources,
                                     const std::vector<AddTile>& adds, const ViewOptions& options,
                                     const HiddenGames& hidden, const HomeChoices& home,
                                     const PlayerFolders& folders, const RunningGames& running);

} // namespace opensu::library
