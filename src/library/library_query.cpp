#include "library_query.hpp"

#include <algorithm>
#include <array>
#include <numeric>
#include <optional>
#include <span>
#include <utility>
#include <variant>

#include "player_folders.hpp"
#include "rom_systems.hpp"
#include "sections.hpp"
#include "text_fold.hpp"
#include "titles.hpp"

namespace opensu::library {
namespace {

/// The folder key of the store or system `game` belongs to.
std::string sourceKeyOf(const Game& game) {
    if (game.source == Source::Rom) {
        return game.sourceId;
    }
    return key(Folder{launcherOf(game)});
}

/// Whether a launcher of `source` has the folder key `wanted`: the player's own games have two.
bool keyedAs(Source source, const std::string& wanted) {
    return std::ranges::any_of(std::array{false, true}, [source, &wanted](bool wine) {
        return key(Folder{Launcher{.source = source, .wine = wine}}) == wanted;
    });
}

int storeRank(Source source) noexcept {
    return static_cast<int>(source);
}

/// Orders `games` by the options' sort; `Recent` is the catalog's own order. `visibleShelf` puts
/// the installed ones first.
void sortGames(std::vector<Game>& games, const ViewOptions& options) {
    const SortKey sort = options.sort;
    if (sort == SortKey::Recent) {
        order(games, options.installedFirst);
        return;
    }
    std::vector<std::string> names;
    names.reserve(games.size());
    for (const Game& game : games) {
        names.push_back(foldText(game.title));
    }
    std::vector<std::size_t> at(games.size());
    std::iota(at.begin(), at.end(), std::size_t{0});
    std::ranges::stable_sort(at, [&](std::size_t a, std::size_t b) {
        if (sort == SortKey::Store) {
            if (games[a].source != games[b].source) {
                return storeRank(games[a].source) < storeRank(games[b].source);
            }
            if (games[a].sourceId != games[b].sourceId) {
                return games[a].sourceId < games[b].sourceId;
            }
        }
        return names[a] < names[b];
    });
    std::vector<Game> sorted;
    sorted.reserve(games.size());
    for (const std::size_t index : at) {
        sorted.push_back(std::move(games[index]));
    }
    games = std::move(sorted);
}

/// The versions of `game`'s title, top first; `game` alone for one of no title.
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

/// Orders the game tiles of `shelf` by band, each band as it was, with the games not installed
/// after the others when `installedFirst`; the other tiles keep their places.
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

/// Marks each game tile with the other openSUs that have its game and, unless each tile stays its
/// `ownCopy`, shows its title's top copy.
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
            game->updateOnCopy = titles.updatePending(*game);
        }
        game->alsoOn = titles.hostsOf(*game);
    }
}

/// Puts each running game's tile first on Home, adding it where a filter, a hidden mark or Home's
/// choices kept it off.
void leadHome(std::vector<ShelfItem>& shelf, const std::vector<Game>& games,
              const TitleCopies& titles, const RunningGames& running) {
    std::vector<std::string> ids = running.here;
    ids.insert(ids.end(), running.paired.begin(), running.paired.end());
    for (auto id = ids.rbegin(); id != ids.rend(); ++id) {
        const auto game = std::ranges::find(games, *id, &Game::id);
        if (game == games.end()) {
            continue;
        }
        const Game* top = titles.top(*game);
        const auto same = [&](const ShelfItem& item) {
            const auto* tile = std::get_if<Game>(&item);
            return tile != nullptr &&
                   (tile->id == game->id || (top != nullptr && titles.top(*tile) == top));
        };
        ShelfItem lead{*game};
        if (const auto at = std::ranges::find_if(shelf, same); at != shelf.end()) {
            lead = std::move(*at);
            shelf.erase(at);
        }
        shelf.insert(shelf.begin(), std::move(lead));
    }
}

/// A result and how it ranks.
struct Hit {
    ShelfItem item;
    int rank;
    bool folder;
};

} // namespace

bool RunningGames::any(std::span<const Game* const> versions) const {
    return std::ranges::any_of(versions, [this](const Game* version) {
        return std::ranges::find(here, version->id) != here.end() ||
               std::ranges::find(paired, version->id) != paired.end();
    });
}

std::string_view key(SortKey sort) noexcept {
    switch (sort) {
    case SortKey::Recent:
        return "recent";
    case SortKey::Name:
        return "name";
    case SortKey::Store:
        return "store";
    }
    return "recent";
}

std::optional<SortKey> sortKeyOf(std::string_view spelling) noexcept {
    for (const SortKey sort : allSortKeys) {
        if (key(sort) == spelling) {
            return sort;
        }
    }
    return std::nullopt;
}

std::string_view label(SortKey sort) noexcept {
    switch (sort) {
    case SortKey::Recent:
        return "Recently played";
    case SortKey::Name:
        return "Name";
    case SortKey::Store:
        return "Store";
    }
    return "Recently played";
}

HiddenGames::HiddenGames(std::vector<std::string> keys) : keys_{std::move(keys)} {
    std::ranges::sort(keys_);
    keys_.erase(std::ranges::unique(keys_).begin(), keys_.end());
}

bool HiddenGames::contains(const Game& game) const {
    return std::ranges::binary_search(keys_, choiceKey(game));
}

void HiddenGames::set(const Game& game, bool hidden) {
    const std::string wanted = choiceKey(game);
    const auto at = std::ranges::lower_bound(keys_, wanted);
    const bool present = at != keys_.end() && *at == wanted;
    if (hidden && !present) {
        keys_.insert(at, wanted);
    } else if (!hidden && present) {
        keys_.erase(at);
    }
}

std::vector<SourceChoice> sourceChoices(const std::vector<Game>& games,
                                        const std::vector<SourceStatus>& sources) {
    std::vector<SourceChoice> choices{SourceChoice{"", "All sources"}};
    for (const ShelfItem& item : libraryShelf(games, sources, {}, PlayerFolders{})) {
        const std::optional<Folder> folder = folderOf(item);
        if (folder) {
            choices.push_back(SourceChoice{key(*folder), name(*folder)});
        }
    }
    return choices;
}

bool narrowing(const ViewOptions& options) noexcept {
    return options.installedOnly || !options.source.empty() || options.hiddenOnly ||
           !options.search.empty();
}

LibraryView applyOptions(const std::vector<Game>& games, const std::vector<SourceStatus>& sources,
                         const ViewOptions& options, const HiddenGames& hidden) {
    LibraryView view;
    for (const Game& game : games) {
        if (options.installedOnly && !game.installed) {
            continue;
        }
        if (!options.source.empty() && sourceKeyOf(game) != options.source) {
            continue;
        }
        if (hidden.contains(game) != options.hiddenOnly) {
            continue;
        }
        view.games.push_back(game);
    }
    sortGames(view.games, options);
    view.sources = sources;
    if (!options.source.empty()) {
        for (SourceStatus& status : view.sources) {
            if (!keyedAs(status.source, options.source)) {
                status.availability = Availability::Absent;
            }
        }
    }
    return view;
}

std::vector<ShelfItem> searchShelf(const LibraryView& view, const PlayerFolders& folders,
                                   std::string_view text) {
    const std::string needle = foldText(text);
    std::vector<Hit> hits;
    if (needle.empty()) {
        return {};
    }
    const auto consider = [&](ShelfItem item, const std::string& title, bool folder) {
        if (const std::optional<int> rank = matchRank(foldText(title), needle)) {
            hits.push_back(Hit{std::move(item), *rank, folder});
        }
    };
    for (FolderTile& folder : everyFolderTile(view.games, folders)) {
        const std::string named = folder.name;
        consider(std::move(folder), named, true);
    }
    for (ShelfItem& item : libraryShelf(view.games, view.sources, view.adds, PlayerFolders{})) {
        const std::optional<Folder> folder = folderOf(item);
        const auto* add = std::get_if<AddTile>(&item);
        const std::string tile = add != nullptr ? add->name : std::string{giveawaysName};
        consider(item, folder ? name(*folder) : tile, true);
    }
    for (ShelfItem& item : everyGameShelf(view.games)) {
        consider(item, std::get<Game>(item).title, false);
    }
    std::ranges::stable_sort(hits, [](const Hit& a, const Hit& b) {
        if (a.rank != b.rank) {
            return a.rank < b.rank;
        }
        return a.folder && !b.folder;
    });
    std::vector<ShelfItem> out;
    out.reserve(hits.size());
    for (Hit& hit : hits) {
        out.push_back(std::move(hit.item));
    }
    return out;
}

std::string describeResult(const ShelfItem& item) {
    if (const auto* game = std::get_if<Game>(&item)) {
        if (game->source == Source::Rom) {
            const roms::RomSystem* system = roms::systemByKey(game->sourceId);
            return system != nullptr ? std::string{system->label} : game->sourceId;
        }
        std::string stores;
        for (const Source source : game->ownedIn) {
            stores += (stores.empty() ? "" : " \xC2\xB7 ") + std::string{label(source)};
        }
        return stores.empty() ? std::string{label(game->source)} : stores;
    }
    if (std::holds_alternative<Console>(item)) {
        return "Console";
    }
    if (std::holds_alternative<FolderTile>(item)) {
        return "Folder";
    }
    return std::holds_alternative<Launcher>(item) ? "Store" : "Library";
}

bool keepsOwnCopy(const ShelfBrowser& browser, const ViewOptions& options) {
    if (options.search.empty() && browser.folder() &&
        std::holds_alternative<Console>(*browser.folder())) {
        return true;
    }
    if (const std::optional<Source> open = browser.launcher(); open && options.search.empty()) {
        // Another openSU's store, inside its launcher, holds that openSU's copies.
        const std::optional<Folder> folder = browser.folder();
        return *open == Source::Own || *open == Source::Remote ||
               (folder && opensu::library::withinHost(ShelfItem{std::get<Launcher>(*folder)}));
    }
    return std::ranges::any_of(std::array{Source::Own, Source::Remote}, [&options](Source source) {
        return keyedAs(source, options.source);
    });
}

std::vector<ShelfItem> visibleShelf(ShelfBrowser& browser, const std::vector<Game>& games,
                                    const std::vector<SourceStatus>& sources,
                                    const std::vector<AddTile>& adds, const ViewOptions& options,
                                    const HiddenGames& hidden, const HomeChoices& home,
                                    const PlayerFolders& folders, const RunningGames& running) {
    LibraryView view = applyOptions(games, sources, options, hidden);
    view.adds = adds;
    std::vector<ShelfItem> shelf =
        options.search.empty()
            ? browser.shelf(view.games, view.sources, view.adds, home, folders, options.flat)
            : searchShelf(view, folders, options.search);
    const TitleCopies titles{games};
    if (options.search.empty() && browser.section() == Section::Home && !browser.folder()) {
        leadHome(shelf, games, titles, running);
    }
    showCopies(shelf, titles, keepsOwnCopy(browser, options));
    bandGames(shelf, titles, folders, running, options.installedFirst && options.search.empty());
    return shelf;
}

} // namespace opensu::library
