#include "library_query.hpp"

#include <algorithm>
#include <array>
#include <numeric>
#include <optional>
#include <span>
#include <utility>
#include <variant>

#include "own_games.hpp"
#include "player_folders.hpp"
#include "rom_systems.hpp"
#include "sections.hpp"
#include "shelf_order.hpp"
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
    return source.info().place;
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

/// The ranks `matchRank` gives a title, below which a program's name ranks.
constexpr int titleRanks = 4;

/// The titles of a game's `versions`, folded, its own first. The words of a search may be spread
/// over them, a phrase may not.
std::string foldedTitles(const Game& game, const std::vector<const Game*>& versions) {
    std::string out = foldText(game.title);
    for (const Game* version : versions) {
        out += " \n " + foldText(version->title);
        if (!version->portName.empty()) {
            out += " \n " + foldText(version->portName);
        }
    }
    return out;
}

/// How well the program that runs one of a game's `versions` matches folded `needle`, after any
/// title; nothing when none does.
std::optional<int> programRank(const std::vector<const Game*>& versions, std::string_view needle) {
    std::optional<int> best;
    for (const Game* version : versions) {
        const std::optional<int> rank = matchRank(foldText(own::programOf(*version)), needle);
        if (rank && (!best || titleRanks + *rank < *best)) {
            best = titleRanks + *rank;
        }
    }
    return best;
}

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
    const auto consider = [&](ShelfItem item, const std::string& title) {
        if (const std::optional<int> rank = matchRank(foldText(title), needle)) {
            hits.push_back(Hit{std::move(item), *rank, true});
        }
    };
    for (FolderTile& folder : everyFolderTile(view.games, folders)) {
        const std::string named = folder.name;
        consider(std::move(folder), named);
    }
    for (ShelfItem& item : libraryShelf(view.games, view.sources, view.adds, PlayerFolders{})) {
        const std::optional<Folder> folder = folderOf(item);
        const auto* add = std::get_if<AddTile>(&item);
        const auto* place = std::get_if<Place>(&item);
        std::string tile = add != nullptr ? add->name : std::string{};
        if (place != nullptr) {
            tile = place->name();
        }
        consider(item, folder ? name(*folder) : tile);
    }
    const TitleCopies titles{view.games};
    for (ShelfItem& item : everyGameShelf(view.games)) {
        const Game& game = std::get<Game>(item);
        const std::vector<const Game*> versions = titles.ordered(game);
        std::optional<int> rank = matchRank(foldedTitles(game, versions), needle);
        if (!rank) {
            rank = programRank(versions, needle);
        }
        if (rank) {
            hits.push_back(Hit{std::move(item), *rank, false});
        }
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
    if (options.banded) {
        bandGames(shelf, titles, folders, running,
                  options.installedFirst && options.search.empty());
    }
    return shelf;
}

} // namespace opensu::library
