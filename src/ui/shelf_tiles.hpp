// shelf_tiles — the tiles of the shelf on Home and their art: what each entry shows, the folder's
// card, the rows a style shows them in, and which covers are downloading. Every home style
// (`HomeStyle`) lays out and draws these.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "gpu2d/image_loader.hpp"

#include "library/shelf.hpp"
#include "library/shelf_rows.hpp"
#include "observe/observable.hpp"
#include "platform.hpp"
#include "tile.hpp"
#include "tile_artwork.hpp"

namespace opensu::ui {

class ShelfTiles {
  public:
    /// Tile art comes through `images`.
    explicit ShelfTiles(gpu2d::ImageLoader& images) : artwork_{images} {
    }

    /// Replaces the entries, releasing their artwork. A shelf without rows is one flat list.
    void set(library::RowedShelf shelf);
    /// Replaces the entries in place, a tile that stays keeping its art; gives where the tile at
    /// `focus` is now, or its slot when it went.
    [[nodiscard]] std::size_t update(library::RowedShelf shelf, std::size_t focus);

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
    /// Counts the times the entries were replaced, to watch.
    [[nodiscard]] const observe::Observable<std::uint64_t>& replaced() const noexcept {
        return replaced_;
    }
    /// Counts the covers and wide art given to tiles since, to watch; `pictureOf` has one game's.
    [[nodiscard]] const observe::Observable<std::uint64_t>& pictured() const noexcept {
        return pictured_;
    }
    /// The cover and wide art of game `gameId`'s tile; both empty without one.
    [[nodiscard]] std::pair<std::filesystem::path, std::filesystem::path>
    pictureOf(std::string_view gameId) const;
    /// The rows the tiles are in, in order; empty for a flat shelf.
    [[nodiscard]] const std::vector<library::ShelfRow>& rows() const noexcept {
        return rows_;
    }

    /// Asks the image loader for the art of the tiles in `window` and lets go of art far from it
    /// once many are held. Once a frame.
    void requestArtwork(const TileWindow& window);
    /// Tiles in `window` still showing the loading placeholder.
    [[nodiscard]] std::size_t artworkPending(const TileWindow& window) const;
    /// The games in `window` whose artwork is downloading or queued.
    [[nodiscard]] std::vector<std::string> downloading(const TileWindow& window) const;
    /// How many tiles ended up with a loaded portrait texture.
    [[nodiscard]] std::size_t loadedArtwork() const noexcept;

    /// Gives a game's tile artwork that arrived after the shelf was set.
    void setArtwork(std::string_view gameId, const std::filesystem::path& artwork);
    /// Gives a game's tiles its wide art and logo, whichever is there.
    void setWideArt(std::string_view gameId, const std::filesystem::path& wide,
                    const std::filesystem::path& logo);
    /// Gives a game's tile its own icon.
    void setIcon(std::string_view gameId, const std::filesystem::path& icon);
    /// Sets which games' artwork is downloading or queued, which is what a tile's spinner shows;
    /// every other game's is not.
    void setArtworkDownloading(const std::vector<std::string>& gameIds);
    /// A game's artwork is not coming (a confirmed miss, or the round ended): no spinner.
    void artworkSettled(std::string_view gameId);
    /// A game's artwork is on its way again (a cover being fitted for it): its spinner shows.
    void artworkStarted(std::string_view gameId);
    /// Sets how far each game being installed or updated is, in percent, by its id.
    void setInstalling(std::map<std::string, int> percents);
    /// Whether game `gameId`'s tile waits for artwork downloading or queued.
    [[nodiscard]] bool artworkDownloading(std::string_view gameId) const;

  private:
    [[nodiscard]] Tile makeTile(library::ShelfItem item);
    /// What `item` shows, leaving `tile`'s artwork and id.
    void fillTile(Tile& tile, library::ShelfItem item) const;
    /// Notes where each game's tiles are.
    void indexGames();
    /// Puts `installing_` on the tiles.
    void showInstalling();
    /// Runs `change` on each tile of game `gameId`: it can stand in several rows.
    void eachTileOf(std::string_view gameId, const std::function<void(Tile&)>& change);

    std::vector<Tile> tiles_;
    std::vector<library::ShelfRow> rows_;
    observe::Observable<std::uint64_t> replaced_;
    observe::Observable<std::uint64_t> pictured_;
    std::map<std::string, library::FolderArt> folderArt_;
    /// A game's tiles in `tiles_`, by game id.
    std::unordered_multimap<std::string, std::size_t> gameTiles_;
    /// The id the next tile takes.
    std::uint64_t nextTileId_{1};
    TileArtwork artwork_;
    /// What stands for the folder in the XMB's left column.
    std::optional<Tile> header_;
    bool libraryLoading_{false};
    std::map<std::string, int> installing_;
    Platforms platforms_;
};

} // namespace opensu::ui
