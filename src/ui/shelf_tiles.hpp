// shelf_tiles — the tiles of the shelf on Home and their art: what each entry shows, the folder's
// card, and which covers are downloading. Every home style (`HomeStyle`) lays out and draws these.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "gpu2d/image_loader.hpp"

#include "library/shelf.hpp"
#include "platform.hpp"
#include "tile.hpp"
#include "tile_artwork.hpp"

namespace opensu::ui {

class ShelfTiles {
  public:
    /// Tile art comes through `images`.
    explicit ShelfTiles(gpu2d::ImageLoader& images) noexcept : artwork_{images} {
    }

    /// Replaces the entries, releasing their artwork.
    void set(std::vector<library::ShelfItem> items);
    /// Replaces the entries in place, a tile that stays keeping its art; gives where the tile at
    /// `focus` is now, or its slot when it went.
    [[nodiscard]] std::size_t update(std::vector<library::ShelfItem> items, std::size_t focus);

    /// Sets the card the XMB's left column shows inside a folder, standing for the folder, or
    /// clears it (navigation.md §5.4).
    void setHeader(std::optional<library::ShelfItem> header);
    [[nodiscard]] const std::optional<Tile>& header() const noexcept {
        return header_;
    }
    /// Whether a store's first listing is still on its way.
    void setLibraryLoading(bool loading) noexcept {
        libraryLoading_ = loading;
    }
    /// Whether the shelf is empty because the library still loads: a spinner shows, no words.
    [[nodiscard]] bool showsLibraryLoading() const noexcept {
        return libraryLoading_ && tiles_.empty();
    }

    [[nodiscard]] const std::vector<Tile>& tiles() const noexcept {
        return tiles_;
    }

    /// Asks the image loader for the art of the tiles in `window` and lets go of art far from it
    /// once many are held. Once a frame.
    void requestArtwork(const SlotRange& window);
    /// Tiles in `window` still showing the loading placeholder.
    [[nodiscard]] std::size_t artworkPending(const SlotRange& window) const;
    /// The games in `window` whose artwork is downloading or queued.
    [[nodiscard]] std::vector<std::string> downloading(const SlotRange& window) const;
    /// How many tiles ended up with a loaded portrait texture.
    [[nodiscard]] std::size_t loadedArtwork() const noexcept;

    /// Gives a game's tile artwork that arrived after the shelf was set.
    void setArtwork(std::string_view gameId, const std::filesystem::path& artwork);
    /// Gives a game's tile its own icon.
    void setIcon(std::string_view gameId, const std::filesystem::path& icon);
    /// Sets which games' artwork is downloading or queued, which is what a tile's spinner shows;
    /// every other game's is not.
    void setArtworkDownloading(const std::vector<std::string>& gameIds);
    /// A game's artwork is not coming (a confirmed miss, or the round ended): no spinner.
    void artworkSettled(std::string_view gameId);
    /// A game's artwork is on its way again (a cover being fitted for it): its spinner shows.
    void artworkStarted(std::string_view gameId);
    /// Whether game `gameId`'s tile waits for artwork downloading or queued.
    [[nodiscard]] bool artworkDownloading(std::string_view gameId) const;

  private:
    [[nodiscard]] Tile makeTile(library::ShelfItem item);
    /// What `item` shows, leaving `tile`'s artwork and id.
    void fillTile(Tile& tile, library::ShelfItem item) const;
    /// Notes where each game's tile is.
    void indexGames();
    [[nodiscard]] Tile* tileOf(std::string_view gameId);

    std::vector<Tile> tiles_;
    /// A game's tile in `tiles_`, by game id.
    std::unordered_map<std::string, std::size_t> gameTiles_;
    /// The id the next tile takes.
    std::uint64_t nextTileId_{1};
    TileArtwork artwork_;
    /// What stands for the folder in the XMB's left column.
    std::optional<Tile> header_;
    bool libraryLoading_{false};
    Platforms platforms_;
};

} // namespace opensu::ui
