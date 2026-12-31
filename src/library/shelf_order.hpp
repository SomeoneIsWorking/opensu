// shelf_order — how the games of any shelf or row stand: which copy of its title each tile shows,
// and the bands (`Band`) they are in.
#pragma once

#include <vector>

#include "library_query.hpp"
#include "player_folders.hpp"
#include "shelf.hpp"
#include "titles.hpp"

namespace opensu::library {

/// The versions of `game`'s title, top first; `game` alone for one of no title.
[[nodiscard]] std::vector<const Game*> versionsOf(const TitleCopies& titles, const Game& game);

[[nodiscard]] Band bandOf(const TitleCopies& titles, const Game& game, const PlayerFolders& folders,
                          const RunningGames& running);

/// Orders the game tiles of `shelf` by band, each band as it was, with the games not installed
/// after the others when `installedFirst`; the other tiles keep their places.
void bandGames(std::vector<ShelfItem>& shelf, const TitleCopies& titles,
               const PlayerFolders& folders, const RunningGames& running, bool installedFirst);

/// Marks each game tile with the other openSUs that have its game and, unless each tile stays its
/// `ownCopy`, shows its title's top copy and when any
/// version was last played.
void showCopies(std::vector<ShelfItem>& shelf, const TitleCopies& titles, bool ownCopy);

} // namespace opensu::library
