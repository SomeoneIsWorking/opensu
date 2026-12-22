// home_style — one whole look of the home screen: how the shelf's tiles are laid out, moved
// through and drawn, and which of the shell's bars stand round them. The home screen's
// `gpu2d::ui::CellGrid` moves, points at and draws the style in force through it, and the shell
// and the app read the focus from it whatever the style.
#pragma once

#include <chrono>
#include <cstddef>
#include <optional>
#include <string>

#include "gpu2d/ui/cell_grid.hpp"

#include "home_layout.hpp"
#include "library/game.hpp"
#include "library/sections.hpp"
#include "library/shelf.hpp"
#include "shelf_tiles.hpp"
#include "theme/interface_theme.hpp"

namespace opensu::ui {

class HomeStyle : public gpu2d::ui::CellGrid::Cells {
  public:
    using Clock = std::chrono::steady_clock;

    /// The window the style fills, its pixels per dp and the room the bars keep at its edges.
    struct Frame {
        int width{};
        int height{};
        float dp{1.0f};
        float topInset{};
        float bottomInset{};
        float leftInset{};
        float rightInset{};
        /// The toolkit's touch slop in pixels and fling time in seconds, and pixels per dp of a
        /// finger's speed.
        float slop{};
        float flingSeconds{};
        float fingerDp{1.0f};
    };

    /// The tiles are the shelf's, which every style shares.
    explicit HomeStyle(const ShelfTiles& shelf) noexcept : shelf_{shelf} {
    }
    ~HomeStyle() override = default;
    HomeStyle(const HomeStyle&) = delete;
    HomeStyle& operator=(const HomeStyle&) = delete;
    HomeStyle(HomeStyle&&) = delete;
    HomeStyle& operator=(HomeStyle&&) = delete;

    /// Lays the tiles out again in `frame`.
    virtual void setFrame(const Frame& frame) = 0;
    /// The interface theme everything is drawn in.
    virtual void setTheme(const theme::InterfaceTheme& tokens) = 0;
    /// The section the shelf belongs to.
    virtual void setSection(library::Section section) = 0;
    /// The shelf was replaced: focuses tile `focus` and plays the entrance.
    virtual void shelfSet(std::size_t focus) = 0;
    /// The shelf changed in place: the focus rests on tile `focus`; `first` for the first tiles an
    /// empty shelf got.
    virtual void shelfUpdated(std::size_t focus, bool first) = 0;
    /// Pictures landed in the image loader, which tiles may draw without naming them.
    virtual void picturesLanded() = 0;
    /// The tiles whose art is wanted now: those near the canvas.
    [[nodiscard]] virtual SlotRange artWindow() const = 0;

    /// Where the focus is, which can be a slot past the tiles.
    [[nodiscard]] virtual std::size_t focusIndex() const = 0;
    /// Focuses tile `index`; reports whether it moved.
    virtual bool focusTile(std::size_t index) = 0;
    /// Starts the press pulse on the focused tile.
    virtual void pressFocused() = 0;
    /// Whether the controls round the tiles show: not while a page covers them.
    virtual void showPageControls(bool shown) = 0;

    /// Advances motion to `now`.
    virtual void tick(Clock::time_point now) = 0;
    /// Advances past every one-shot motion, for a still frame.
    virtual void settle() = 0;

    /// The title for the top bar's pill; empty where the style draws its own.
    [[nodiscard]] virtual std::string pillTitle() const = 0;
    /// The page shown and how many there are; one for a style without pages.
    [[nodiscard]] virtual int page() const = 0;
    [[nodiscard]] virtual int pageCount() const = 0;

    /// The focused tile, or null for an empty slot.
    [[nodiscard]] const Tile* focusedTile() const;
    /// The focused tile's entry, or null for an empty slot.
    [[nodiscard]] const library::ShelfItem* focusedItem() const;
    /// The focused game, or null when a console or an empty slot has focus.
    [[nodiscard]] const library::Game* focusedGame() const;
    /// The folder the focused tile opens, or nothing for a game or an empty slot.
    [[nodiscard]] std::optional<library::Folder> focusedFolder() const;
    /// Whether the focused tile is Giveaways.
    [[nodiscard]] bool focusedGiveaways() const;
    /// The focused add tile, or null when another tile or an empty slot has focus.
    [[nodiscard]] const library::AddTile* focusedAdd() const;
    /// The title the focused entry shows, empty for an empty slot.
    [[nodiscard]] std::string focusedTitle() const;
    /// The focused entry's title with where else a game is (`whereElse`), or what an empty shelf
    /// says.
    [[nodiscard]] std::string focusedHeading() const;

  protected:
    [[nodiscard]] const ShelfTiles& shelf() const noexcept {
        return shelf_;
    }
    [[nodiscard]] const std::vector<Tile>& tiles() const noexcept {
        return shelf_.tiles();
    }

  private:
    const ShelfTiles& shelf_;
};

} // namespace opensu::ui
