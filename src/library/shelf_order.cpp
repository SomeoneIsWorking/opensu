#include "shelf_order.hpp"

#include <algorithm>
#include <utility>
#include <variant>

namespace opensu::library {

std::vector<const Game*> versionsOf(const TitleCopies& titles, const Game& game) {
    std::vector<const Game*> versions = titles.ordered(game);
    if (versions.empty()) {
        versions.push_back(&game);
    }
    return versions;
}

Band bandOf(const TitleCopies& titles, const Game& game, const PlayerFolders& folders,
            const RunningGames& running) {
    const std::vector<const Game*> versions = versionsOf(titles, game);
    if (running.any(versions)) {
        return Band::Running;
    }
    if (folders.holds(favouritesId, gameSlot(versions))) {
        return Band::Favourite;
    }
    return Band::Rest;
}

void bandGames(std::vector<ShelfItem>& shelf, const TitleCopies& titles,
               const PlayerFolders& folders, const RunningGames& running, bool installedFirst) {
    struct Placed {
        bool last;
        Band band;
        ShelfItem item;
    };
    std::vector<std::size_t> slots;
    std::vector<Placed> placed;
    for (std::size_t at = 0; at < shelf.size(); ++at) {
        if (const auto* game = std::get_if<Game>(&shelf[at])) {
            const Band band = bandOf(titles, *game, folders, running);
            const bool last = installedFirst && !game->installed && band != Band::Running;
            slots.push_back(at);
            placed.push_back(Placed{last, band, std::move(shelf[at])});
        }
    }
    std::ranges::stable_sort(placed, {}, [](const Placed& tile) {
        return std::pair{tile.last, tile.band};
    });
    for (std::size_t i = 0; i < slots.size(); ++i) {
        shelf[slots[i]] = std::move(placed[i].item);
    }
}

void showCopies(std::vector<ShelfItem>& shelf, const TitleCopies& titles, bool ownCopy) {
    for (ShelfItem& item : shelf) {
        auto* game = std::get_if<Game>(&item);
        const Game* copy = game != nullptr ? titles.top(*game) : nullptr;
        if (copy == nullptr) {
            continue;
        }
        if (!ownCopy) {
            if (copy->id != game->id) {
                std::vector<Source> stores = std::move(game->ownedIn);
                *game = *copy;
                game->ownedIn = std::move(stores);
            }
            game->lastPlayed = lastPlayedOf(titles.ordered(*game));
            game->updateOnCopy = titles.updatePending(*game);
        }
        game->alsoOn = titles.hostsOf(*game);
    }
}

} // namespace opensu::library
