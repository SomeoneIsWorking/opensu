#include "shelf_tiles.hpp"

#include <algorithm>
#include <utility>
#include <variant>

#include "lucent/text.h"
#include "runner_mark.hpp"

namespace opensu::ui {
namespace {

std::string gameCount(std::size_t games) {
    return lucent::text::counted(games, "game");
}

/// What a tile stands for across a catalogue update: a game by its id, a folder by its key.
std::string shelfKey(const library::ShelfItem& item) {
    if (const auto* game = std::get_if<library::Game>(&item)) {
        return game->id;
    }
    if (const auto* place = std::get_if<library::Place>(&item)) {
        return std::string{place->key()};
    }
    if (const auto* add = std::get_if<library::AddTile>(&item)) {
        return "add:" + add->id;
    }
    const std::optional<library::Folder> folder = library::folderOf(item);
    return folder ? "folder:" + library::key(*folder) : std::string{};
}

std::string shelfKey(const Tile& tile) {
    return shelfKey(tile.item);
}

/// What each entry stands for across an update: itself, in the row it is in.
template <typename Entry>
std::vector<std::string> keysOf(const std::vector<Entry>& entries,
                                const std::vector<library::ShelfRow>& rows) {
    std::vector<std::string> keys;
    keys.reserve(entries.size());
    for (const Entry& entry : entries) {
        keys.push_back(shelfKey(entry));
    }
    std::size_t at = 0;
    for (const library::ShelfRow& row : rows) {
        for (std::size_t i = 0; i < row.count && at < keys.size(); ++i, ++at) {
            keys[at] += "@" + row.id;
        }
    }
    return keys;
}

/// The files a tile's art comes from: its cover, else the wide art in its place.
std::pair<std::filesystem::path, std::filesystem::path> artPaths(const library::ShelfItem& item) {
    if (const auto* game = std::get_if<library::Game>(&item)) {
        return {game->artwork, game->artwork.empty() ? game->artworkWide : std::filesystem::path{}};
    }
    return {{}, {}};
}

} // namespace

Tile ShelfTiles::makeTile(library::ShelfItem item) {
    Tile tile;
    fillTile(tile, std::move(item));
    tile.id = nextTileId_++;
    return tile;
}

void ShelfTiles::fillTile(Tile& tile, library::ShelfItem item) const {
    tile.item = std::move(item);
    tile.platform = platforms_.forItem(tile.item);
    tile.title.clear();
    tile.caption.clear();
    tile.logo.reset();
    tile.runner.reset();
    tile.folderArt = {};
    if (const std::optional<library::Folder> folder = library::folderOf(tile.item)) {
        tile.title = library::name(*folder);
        if (const auto art = folderArt_.find(library::key(*folder)); art != folderArt_.end()) {
            tile.folderArt = art->second;
        }
    }
    if (const auto* console = std::get_if<library::Console>(&tile.item)) {
        tile.caption = gameCount(console->games);
    } else if (const auto* launcher = std::get_if<library::Launcher>(&tile.item)) {
        tile.caption = launcher->loading ? std::string{} : gameCount(launcher->games);
        if (launcher->source == library::Source::Remote) {
            tile.caption = !launcher->online           ? "Offline · " + gameCount(launcher->games)
                           : launcher->playing.empty() ? "Online · " + gameCount(launcher->games)
                                                       : "Playing " + launcher->playing;
        }
        tile.logo = launcher->source == library::Source::Own ? systemIcon(launcher->wine)
                                                             : iconFor(launcher->source);
    } else if (const auto* place = std::get_if<library::Place>(&tile.item)) {
        tile.title = std::string{place->name()};
        tile.caption = std::string{place->caption()};
        if (place->kind == library::PlaceKind::Friends) {
            tile.logo = Icon::People;
        }
    } else if (const auto* add = std::get_if<library::AddTile>(&tile.item)) {
        tile.title = add->name;
        tile.caption = add->caption;
    } else if (const auto* folder = std::get_if<library::FolderTile>(&tile.item)) {
        tile.caption = folder->folders == 0 ? gameCount(folder->games)
                                            : lucent::text::counted(folder->folders, "folder") +
                                                  " · " + gameCount(folder->games);
        tile.logo = folderIcon(folder->icon);
    } else {
        tile.runner = runnerMark(std::get<library::Game>(tile.item));
    }
}

void ShelfTiles::indexGames() {
    gameTiles_.clear();
    for (std::size_t i = 0; i < tiles_.size(); ++i) {
        if (const auto* game = std::get_if<library::Game>(&tiles_[i].item)) {
            gameTiles_.emplace(game->id, i);
        }
    }
    showInstalling();
    showSuspended();
}

void ShelfTiles::set(library::RowedShelf shelf) {
    artwork_.beginShelf(tiles_);
    tiles_.clear();
    folderArt_ = std::move(shelf.folderArt);
    tiles_.reserve(shelf.items.size());
    for (library::ShelfItem& item : shelf.items) {
        tiles_.push_back(makeTile(std::move(item)));
    }
    rows_ = std::move(shelf.rows);
    indexGames();
    replaced_.set(replaced_.get() + 1);
}

std::size_t ShelfTiles::update(library::RowedShelf shelf, std::size_t focus) {
    std::vector<Tile> old = std::exchange(tiles_, {});
    const std::vector<std::string> before = keysOf(old, rows_);
    const std::string focused = focus < old.size() ? before[focus] : std::string{};
    const std::string entry = focus < old.size() ? shelfKey(old[focus].item) : std::string{};
    const bool regrouped = rows_.empty() != shelf.rows.empty();
    std::unordered_map<std::string, std::size_t> place;
    for (std::size_t i = 0; i < old.size(); ++i) {
        place.emplace(before[i], i);
    }
    folderArt_ = std::move(shelf.folderArt);
    tiles_.reserve(shelf.items.size());
    std::vector<bool> carried(old.size(), false);
    const std::vector<std::string> keys = keysOf(shelf.items, shelf.rows);
    for (std::size_t i = 0; i < shelf.items.size(); ++i) {
        const auto found = place.find(keys[i]);
        if (found != place.end() && !carried[found->second]) {
            carried[found->second] = true;
            Tile& tile = old[found->second];
            const auto art = artPaths(tile.item);
            fillTile(tile, std::move(shelf.items[i]));
            if (artPaths(tile.item) != art) {
                TileArtwork::unload(tile);
            }
            tiles_.push_back(std::move(tile));
        } else {
            tiles_.push_back(makeTile(std::move(shelf.items[i])));
        }
    }
    rows_ = std::move(shelf.rows);
    indexGames();
    replaced_.set(replaced_.get() + 1);
    // Into rows or out of them, the focus stays on what it was on.
    if (regrouped && !entry.empty()) {
        const auto at = std::ranges::find_if(tiles_, [&entry](const Tile& tile) {
            return shelfKey(tile.item) == entry;
        });
        if (at != tiles_.end()) {
            return static_cast<std::size_t>(at - tiles_.begin());
        }
        return 0;
    }
    // A focused tile that went keeps its slot, so the focus goes to the tile now in it.
    if (!focused.empty()) {
        if (const auto at = std::ranges::find(keys, focused); at != keys.end()) {
            return static_cast<std::size_t>(at - keys.begin());
        }
    }
    return tiles_.empty() ? 0 : std::min(focus, tiles_.size() - 1);
}

void ShelfTiles::requestArtwork(const TileWindow& window) {
    artwork_.request(tiles_, window);
}

std::size_t ShelfTiles::artworkPending(const TileWindow& window) const {
    return TileArtwork::pending(tiles_, window);
}

std::size_t ShelfTiles::loadedArtwork() const noexcept {
    return static_cast<std::size_t>(std::ranges::count_if(tiles_, [](const Tile& tile) {
        return tile.portrait.texture() != nullptr;
    }));
}

void ShelfTiles::eachTileOf(std::string_view gameId, const std::function<void(Tile&)>& change) {
    const auto [first, last] = gameTiles_.equal_range(std::string{gameId});
    for (auto at = first; at != last; ++at) {
        change(tiles_[at->second]);
    }
}

void ShelfTiles::setArtwork(std::string_view gameId, const std::filesystem::path& artwork) {
    eachTileOf(gameId, [&artwork](Tile& tile) {
        std::get<library::Game>(tile.item).artwork = artwork;
        TileArtwork::unload(tile);
        tile.artDownloading = false;
    });
    pictured_.set(pictured_.get() + 1);
}

std::pair<std::filesystem::path, std::filesystem::path>
ShelfTiles::pictureOf(std::string_view gameId) const {
    const auto found = gameTiles_.find(std::string{gameId});
    if (found == gameTiles_.end()) {
        return {};
    }
    const auto& game = std::get<library::Game>(tiles_[found->second].item);
    return {game.artwork, game.artworkWide};
}

void ShelfTiles::setWideArt(std::string_view gameId, const std::filesystem::path& wide,
                            const std::filesystem::path& logo) {
    eachTileOf(gameId, [&wide, &logo](Tile& tile) {
        auto& game = std::get<library::Game>(tile.item);
        if (!logo.empty()) {
            game.logo = logo;
        }
        if (!wide.empty() && wide != game.artworkWide) {
            game.artworkWide = wide;
            if (game.artwork.empty()) {
                TileArtwork::unload(tile);
            }
        }
    });
    pictured_.set(pictured_.get() + 1);
}

void ShelfTiles::setIcon(std::string_view gameId, const std::filesystem::path& icon) {
    eachTileOf(gameId, [&icon](Tile& tile) {
        std::get<library::Game>(tile.item).icon = icon;
        TileArtwork::unload(tile);
    });
}

void ShelfTiles::setArtworkDownloading(const std::vector<std::string>& gameIds) {
    for (Tile& tile : tiles_) {
        tile.artDownloading = false;
    }
    for (const std::string& id : gameIds) {
        artworkStarted(id);
    }
}

std::vector<std::string> ShelfTiles::downloading(const TileWindow& window) const {
    std::vector<std::string> ids;
    for (const SlotRange& run : window) {
        for (std::size_t index = run.first; index < run.last && index < tiles_.size(); ++index) {
            const auto* game = std::get_if<library::Game>(&tiles_[index].item);
            if (game != nullptr && tiles_[index].artDownloading &&
                std::ranges::find(ids, game->id) == ids.end()) {
                ids.push_back(game->id);
            }
        }
    }
    return ids;
}

void ShelfTiles::artworkSettled(std::string_view gameId) {
    eachTileOf(gameId, [](Tile& tile) {
        tile.artDownloading = false;
    });
}

void ShelfTiles::artworkStarted(std::string_view gameId) {
    eachTileOf(gameId, [](Tile& tile) {
        tile.artDownloading = true;
    });
}

void ShelfTiles::showInstalling() {
    for (Tile& tile : tiles_) {
        tile.installing.reset();
    }
    for (const auto& [id, percent] : installing_) {
        eachTileOf(id, [percent](Tile& tile) {
            tile.installing = percent;
        });
    }
}

void ShelfTiles::showSuspended() {
    for (Tile& tile : tiles_) {
        const auto* game = std::get_if<library::Game>(&tile.item);
        tile.suspended = game != nullptr && suspended_.contains(game->id);
    }
}

void ShelfTiles::setSuspended(std::set<std::string> gameIds) {
    if (gameIds == suspended_) {
        return;
    }
    suspended_ = std::move(gameIds);
    showSuspended();
}

void ShelfTiles::setInstalling(std::map<std::string, int> percents) {
    if (percents == installing_) {
        return;
    }
    installing_ = std::move(percents);
    showInstalling();
}

bool ShelfTiles::artworkDownloading(std::string_view gameId) const {
    const auto found = gameTiles_.find(std::string{gameId});
    return found != gameTiles_.end() && tiles_[found->second].artDownloading;
}

} // namespace opensu::ui
