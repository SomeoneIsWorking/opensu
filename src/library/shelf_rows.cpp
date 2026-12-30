#include "shelf_rows.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <iterator>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <variant>

#include "shelf_order.hpp"

namespace opensu::library {
namespace {

using When = std::chrono::system_clock::time_point;

/// Adds `items` as a row; none for no items.
void addRow(RowedShelf& shelf, ShelfRow row, std::vector<ShelfItem> items) {
    if (items.empty()) {
        return;
    }
    row.count = items.size();
    shelf.rows.push_back(std::move(row));
    std::ranges::move(items, std::back_inserter(shelf.items));
}

/// Home's rows, from the library as the options leave it.
class HomeRows {
  public:
    HomeRows(const std::vector<Game>& everyGame, const LibraryView& view,
             const ViewOptions& options, const HomeChoices& home, const PlayerFolders& folders,
             const RunningGames& running)
        : titles_{everyGame}, view_{view}, options_{options}, home_{home}, folders_{folders},
          running_{running} {
    }

    [[nodiscard]] RowedShelf build() const {
        RowedShelf shelf;
        addRow(shelf, {.id = "recent", .title = "Continue playing"}, recent());
        for (const FolderTile& folder : folderTiles(view_.games, folders_, {})) {
            if (folder.builtIn) {
                addFolder(shelf, folder);
            }
        }
        for (const ShelfItem& item : libraryShelf(view_.games, view_.sources, {}, folders_)) {
            const auto* own = std::get_if<FolderTile>(&item);
            const auto* console = std::get_if<Console>(&item);
            const bool off =
                console != nullptr &&
                !home_.holds(HomeChoices::consoleKey(console->system), consoleOnHomeByDefault);
            if (const std::optional<Folder> folder = folderOf(item);
                folder && !off && (own == nullptr || !own->builtIn)) {
                addFolder(shelf, *folder);
            }
        }
        return shelf;
    }

  private:
    [[nodiscard]] bool takenOff(std::span<const Game* const> versions) const {
        const auto choice = home_.entries().find(gameSlot(versions).key);
        return choice != home_.entries().end() && choice->second == HomeChoice::Removed;
    }

    [[nodiscard]] bool takenOff(const ShelfItem& item) const {
        const auto* game = std::get_if<Game>(&item);
        return game != nullptr && takenOff(versionsOf(titles_, *game));
    }

    /// The games running, then those played, the latest first.
    [[nodiscard]] std::vector<ShelfItem> recent() const {
        struct Played {
            When at;
            ShelfItem item;
        };
        std::vector<Played> played;
        for (ShelfItem& item : everyGameShelf(view_.games)) {
            const std::vector<const Game*> versions = versionsOf(titles_, std::get<Game>(item));
            std::optional<When> last;
            for (const Game* version : versions) {
                last = std::max(last, version->lastPlayed);
            }
            if (running_.any(versions)) {
                last = When::max();
            }
            if (last && !takenOff(versions)) {
                played.push_back(Played{*last, std::move(item)});
            }
        }
        std::ranges::stable_sort(played, std::ranges::greater{}, &Played::at);
        std::vector<ShelfItem> items;
        for (Played& each : std::span{played}.first(std::min(played.size(), homeRowTiles))) {
            items.push_back(std::move(each.item));
        }
        showCopies(items, titles_, false);
        return items;
    }

    void addFolder(RowedShelf& shelf, const Folder& folder) const {
        const auto* launcher = std::get_if<Launcher>(&folder);
        const bool host = launcher != nullptr && launcher->source == Source::Remote;
        std::vector<ShelfItem> items =
            host ? hostHome(*launcher) : folderShelf(view_.games, folders_, folder);
        std::erase_if(items, [this](const ShelfItem& item) {
            return takenOff(item);
        });
        // As its own page shows them: a console's and the player's own games stand for themselves.
        const bool ownCopy = std::holds_alternative<Console>(folder) ||
                             (launcher != nullptr && (host || launcher->source == Source::Own));
        showCopies(items, titles_, ownCopy);
        bandGames(items, titles_, folders_, running_, options_.installedFirst);
        if (items.size() > homeRowTiles) {
            items.erase(items.begin() + static_cast<std::ptrdiff_t>(homeRowTiles), items.end());
            items.push_back(std::visit(
                [](const auto& whole) {
                    return ShelfItem{whole};
                },
                folder));
        }
        addRow(shelf, {.id = key(folder), .title = name(folder)}, std::move(items));
    }

    /// The games on another openSU's Home, in its order, or what it has when its Home is bare.
    [[nodiscard]] std::vector<ShelfItem> hostHome(const Launcher& host) const {
        std::vector<const Game*> games;
        for (const Game& game : view_.games) {
            if (game.source == Source::Remote && game.hostId == host.hostId && game.remote.home) {
                games.push_back(&game);
            }
        }
        std::ranges::stable_sort(games, {}, [](const Game* game) {
            return *game->remote.home;
        });
        std::vector<ShelfItem> items;
        items.reserve(games.size());
        for (const Game* game : games) {
            items.emplace_back(*game);
        }
        return items.empty() ? launcherShelf(view_.games, host) : items;
    }

    TitleCopies titles_;
    const LibraryView& view_;
    const ViewOptions& options_;
    const HomeChoices& home_;
    const PlayerFolders& folders_;
    const RunningGames& running_;
};

/// The kinds a page's tiles are put in rows by, in their order.
enum class Kind : std::uint8_t { Folders, Stores, Consoles, Games, Adds };

Kind kindOf(const ShelfItem& item) {
    if (std::holds_alternative<FolderTile>(item)) {
        return Kind::Folders;
    }
    if (std::holds_alternative<Launcher>(item) || std::holds_alternative<Place>(item)) {
        return Kind::Stores;
    }
    if (std::holds_alternative<Console>(item)) {
        return Kind::Consoles;
    }
    return std::holds_alternative<AddTile>(item) ? Kind::Adds : Kind::Games;
}

/// What a page's games are called: the folder they are in, or what was searched for.
std::string gamesTitle(const ShelfBrowser& browser, const ViewOptions& options,
                       const PlayerFolders& folders) {
    if (!options.search.empty()) {
        return "Results for “" + options.search + "”";
    }
    if (const std::optional<Folder> folder = browser.folder()) {
        return name(*folder);
    }
    const PlayerFolder* tab = folders.find(browser.tab().folder);
    return tab == nullptr ? "Games" : tab->name;
}

RowedShelf byKind(std::vector<ShelfItem> items, std::string games) {
    struct Group {
        Kind kind;
        std::string id;
        std::string title;
    };
    const std::array groups{Group{Kind::Folders, "folders", "Folders"},
                            Group{Kind::Stores, "stores", "Stores"},
                            Group{Kind::Consoles, "consoles", "Consoles"},
                            Group{Kind::Games, "games", std::move(games)},
                            Group{Kind::Adds, "adds", "Add to the library"}};
    RowedShelf shelf;
    for (const Group& group : groups) {
        std::vector<ShelfItem> row;
        for (ShelfItem& item : items) {
            if (kindOf(item) == group.kind) {
                row.push_back(std::move(item));
            }
        }
        addRow(shelf, {.id = group.id, .title = group.title, .wraps = true}, std::move(row));
    }
    return shelf;
}

/// The art that stands for a folder of `items`.
std::optional<FolderArt> artOf(const std::vector<ShelfItem>& items) {
    const Game* best = nullptr;
    const auto rank = [](const Game& game) {
        return std::pair{!game.artworkWide.empty(), game.lastPlayed};
    };
    for (const ShelfItem& item : items) {
        const auto* game = std::get_if<Game>(&item);
        if (game != nullptr && (!game->artworkWide.empty() || !game->artwork.empty()) &&
            (best == nullptr || rank(*game) > rank(*best))) {
            best = game;
        }
    }
    return best == nullptr ? std::nullopt
                           : std::optional{FolderArt{best->artworkWide, best->artwork}};
}

} // namespace

RowedShelf visibleRows(ShelfBrowser& browser, const std::vector<Game>& games,
                       const std::vector<SourceStatus>& sources, const std::vector<AddTile>& adds,
                       const ViewOptions& options, const HiddenGames& hidden,
                       const HomeChoices& home, const PlayerFolders& folders,
                       const RunningGames& running) {
    // The page's own shelf first: it says where the browser is once emptied folders are left.
    std::vector<ShelfItem> page =
        visibleShelf(browser, games, sources, adds, options, hidden, home, folders, running);
    const LibraryView view = applyOptions(games, sources, options, hidden, folders);
    RowedShelf shelf;
    if (options.search.empty() && browser.section() == Section::Home && !browser.folder() &&
        !options.flat.contains(browser.page())) {
        shelf = HomeRows{games, view, options, home, folders, running}.build();
        if (shelf.items.empty() && !anyLoading(sources)) {
            shelf = byKind({adds.begin(), adds.end()}, {});
        }
    } else {
        shelf = byKind(std::move(page), gamesTitle(browser, options, folders));
    }
    const TitleCopies titles{games};
    for (ShelfItem& item : shelf.items) {
        if (auto* game = std::get_if<Game>(&item)) {
            game->favourite = folders.holds(favouritesId, gameSlot(versionsOf(titles, *game)));
        } else if (const std::optional<Folder> folder = folderOf(item)) {
            if (std::optional<FolderArt> art = artOf(folderShelf(view.games, folders, *folder))) {
                shelf.folderArt.insert_or_assign(key(*folder), std::move(*art));
            }
        }
    }
    return shelf;
}

} // namespace opensu::library
