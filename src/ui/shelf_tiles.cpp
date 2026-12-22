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
    if (std::holds_alternative<library::Giveaways>(item)) {
        return "giveaways";
    }
    if (const auto* add = std::get_if<library::AddTile>(&item)) {
        return "add:" + add->id;
    }
    const std::optional<library::Folder> folder = library::folderOf(item);
    return folder ? "folder:" + library::key(*folder) : std::string{};
}

std::pair<std::filesystem::path, std::filesystem::path> artPaths(const library::ShelfItem& item) {
    if (const auto* game = std::get_if<library::Game>(&item)) {
        return {game->artwork, game->artworkWide};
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
    if (const std::optional<library::Folder> folder = library::folderOf(tile.item)) {
        tile.title = library::name(*folder);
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
    } else if (std::holds_alternative<library::Giveaways>(tile.item)) {
        tile.title = std::string{library::giveawaysName};
        tile.caption = "Free to keep";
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

void ShelfTiles::setHeader(std::optional<library::ShelfItem> header) {
    if (header_) {
        TileArtwork::unload(*header_);
    }
    header_.reset();
    if (header) {
        header_ = makeTile(std::move(*header));
    }
}

void ShelfTiles::indexGames() {
    gameTiles_.clear();
    for (std::size_t i = 0; i < tiles_.size(); ++i) {
        if (const auto* game = std::get_if<library::Game>(&tiles_[i].item)) {
            gameTiles_.emplace(game->id, i);
        }
    }
}

void ShelfTiles::set(std::vector<library::ShelfItem> items) {
    artwork_.beginShelf(tiles_, header_);
    tiles_.clear();
    tiles_.reserve(items.size());
    for (library::ShelfItem& item : items) {
        tiles_.push_back(makeTile(std::move(item)));
    }
    indexGames();
}

std::size_t ShelfTiles::update(std::vector<library::ShelfItem> items, std::size_t focus) {
    const std::string focused =
        focus < tiles_.size() ? shelfKey(tiles_[focus].item) : std::string{};
    std::unordered_map<std::string, std::size_t> before;
    for (std::size_t i = 0; i < tiles_.size(); ++i) {
        before.emplace(shelfKey(tiles_[i].item), i);
    }
    std::vector<Tile> next;
    next.reserve(items.size());
    std::vector<bool> carried(tiles_.size(), false);
    for (library::ShelfItem& item : items) {
        const std::string key = shelfKey(item);
        const auto found = before.find(key);
        if (found != before.end() && !carried[found->second]) {
            carried[found->second] = true;
            Tile& tile = tiles_[found->second];
            const auto art = artPaths(tile.item);
            fillTile(tile, std::move(item));
            if (artPaths(tile.item) != art) {
                TileArtwork::unload(tile);
            }
            next.push_back(std::move(tile));
        } else {
            next.push_back(makeTile(std::move(item)));
        }
    }
    for (std::size_t i = 0; i < tiles_.size(); ++i) {
        if (!carried[i]) {
            TileArtwork::unload(tiles_[i]);
        }
    }
    tiles_ = std::move(next);
    indexGames();
    // A focused tile that went keeps its slot, so the focus goes to the tile now in it.
    if (!focused.empty()) {
        const auto at = std::ranges::find_if(tiles_, [&focused](const Tile& tile) {
            return shelfKey(tile.item) == focused;
        });
        if (at != tiles_.end()) {
            return static_cast<std::size_t>(at - tiles_.begin());
        }
    }
    return tiles_.empty() ? 0 : std::min(focus, tiles_.size() - 1);
}

void ShelfTiles::requestArtwork(const SlotRange& window) {
    artwork_.request(tiles_, header_, window);
}

std::size_t ShelfTiles::artworkPending(const SlotRange& window) const {
    return TileArtwork::pending(tiles_, header_, window);
}

std::size_t ShelfTiles::loadedArtwork() const noexcept {
    return static_cast<std::size_t>(std::ranges::count_if(tiles_, [](const Tile& tile) {
        return tile.portrait.texture() != nullptr;
    }));
}

Tile* ShelfTiles::tileOf(std::string_view gameId) {
    const auto found = gameTiles_.find(std::string{gameId});
    return found == gameTiles_.end() ? nullptr : &tiles_[found->second];
}

void ShelfTiles::setArtwork(std::string_view gameId, const std::filesystem::path& artwork) {
    if (Tile* tile = tileOf(gameId)) {
        std::get<library::Game>(tile->item).artwork = artwork;
        TileArtwork::unload(*tile);
        tile->artDownloading = false;
    }
}

void ShelfTiles::setIcon(std::string_view gameId, const std::filesystem::path& icon) {
    if (Tile* tile = tileOf(gameId)) {
        std::get<library::Game>(tile->item).icon = icon;
        TileArtwork::unload(*tile);
    }
}

void ShelfTiles::setArtworkDownloading(const std::vector<std::string>& gameIds) {
    for (Tile& tile : tiles_) {
        tile.artDownloading = false;
    }
    for (const std::string& id : gameIds) {
        artworkStarted(id);
    }
}

std::vector<std::string> ShelfTiles::downloading(const SlotRange& window) const {
    std::vector<std::string> ids;
    for (std::size_t index = window.first; index < window.last; ++index) {
        const auto* game = std::get_if<library::Game>(&tiles_[index].item);
        if (game != nullptr && tiles_[index].artDownloading) {
            ids.push_back(game->id);
        }
    }
    return ids;
}

void ShelfTiles::artworkSettled(std::string_view gameId) {
    if (Tile* tile = tileOf(gameId)) {
        tile->artDownloading = false;
    }
}

void ShelfTiles::artworkStarted(std::string_view gameId) {
    if (Tile* tile = tileOf(gameId)) {
        tile->artDownloading = true;
    }
}

bool ShelfTiles::artworkDownloading(std::string_view gameId) const {
    const auto found = gameTiles_.find(std::string{gameId});
    return found != gameTiles_.end() && tiles_[found->second].artDownloading;
}

} // namespace opensu::ui
