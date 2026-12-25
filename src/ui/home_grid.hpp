// home_grid — iiSU's home style: the shelf's tiles as the grid (Flow or Paged) or Home's
// list with details.
//
// Composes the grid's owners: layout (where cells sit, or the list's rows), focus (which tile a
// press reaches), motion (time-based scale and scroll), and the tile, list, pill and arrow
// painters. It is the cells of the home screen's `gpu2d::ui::CellGrid`, which moves, points at
// and draws them through it.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <SDL3/SDL_gpu.h>

#include "gpu2d/ui/cell_grid.hpp"
#include "gpu2d/ui/scroll_bar.hpp"

#include "config/config.hpp"
#include "console_art.hpp"
#include "grid_focus.hpp"
#include "home_layout.hpp"
#include "home_style.hpp"
#include "interface_text.hpp"
#include "library/sections.hpp"
#include "list_layout.hpp"
#include "list_painter.hpp"
#include "page_arrow.hpp"
#include "page_pill.hpp"
#include "paint.hpp"
#include "platform.hpp"
#include "section_view.hpp"
#include "theme/interface_theme.hpp"
#include "tile.hpp"
#include "tile_motion.hpp"
#include "tile_painter.hpp"
#include "vector_icon.hpp"

namespace opensu::ui {

class HomeGrid final : public HomeStyle {
  public:
    HomeGrid(config::HomeMode mode, const ShelfTiles& shelf, InterfaceText& text, IconAtlas& icons,
             ConsoleArt& consoleArt);
    ~HomeGrid() override = default;
    HomeGrid(const HomeGrid&) = delete;
    HomeGrid& operator=(const HomeGrid&) = delete;
    HomeGrid(HomeGrid&&) = delete;
    HomeGrid& operator=(HomeGrid&&) = delete;

    // HomeStyle.
    void setFrame(const Frame& frame) override;
    void setTheme(const theme::InterfaceTheme& tokens) override;
    [[nodiscard]] artwork::CoverShape coverShape() const override;
    /// Home fills its pages with empty slots, Library does not.
    void setSection(const library::Tab& tab) override;
    void shelfSet(std::size_t focus) override;
    void shelfUpdated(std::size_t focus, bool first) override;
    void picturesLanded() override {
        stillStale_ = true;
    }
    [[nodiscard]] TileWindow artWindow() const override;
    [[nodiscard]] std::size_t focusIndex() const override {
        return focus_.index();
    }
    /// Focuses slot `index` of the grid or tile `index` of the list.
    bool focusTile(std::size_t index) override;
    void pressFocused() override;
    /// The page pill and arrows.
    void showPageControls(bool shown) override {
        pageControls_ = shown;
    }
    void tick(Clock::time_point now) override;
    void settle() override;
    /// The grid's; the list draws its own.
    [[nodiscard]] std::string pillTitle() const override;
    [[nodiscard]] int page() const override {
        return page_;
    }
    [[nodiscard]] int pageCount() const override {
        return layout_.pageCount();
    }

    [[nodiscard]] Presentation presentation() const noexcept {
        return presentationOf(section_, mode_);
    }
    /// Sets iiSU's icon size level (1 to 20) the grid and the list are laid out at.
    void setIconSize(int level);
    [[nodiscard]] int iconSize() const noexcept {
        return iconSize_;
    }
    /// Sets how the home grid scrolls; takes effect in place.
    void setHomeMode(config::HomeMode mode);

    // CellGrid::Cells: the D-pad, the pointer and the wheel, and drawing.
    bool move(gpu2d::ui::Direction direction) override;
    bool focus(std::size_t index) override;
    bool turn(std::size_t page) override;
    bool step(int steps) override;
    /// A drag along the shelf: a grid follows the finger and a Paged one flips on release by
    /// iiSU's rule (pb0.onTouchEvent); the list steps a row each pitch dragged.
    [[nodiscard]] bool takesDrag(Point by) const override;
    bool drag(Point by) override;
    bool release(Point velocity) override;
    [[nodiscard]] std::optional<gpu2d::ui::CellGrid::Spot> at(Point at) const override;
    void paint(gpu2d::ui::Painter& painter, const gpu2d::Rect& frame) override;
    /// The clock: the focused tile's ring turns every frame it is shown.
    void print(gpu2d::ui::PrintContext& context) const override;

    [[nodiscard]] const HomeLayout& layout() const noexcept {
        return layout_;
    }

  private:
    [[nodiscard]] HomeLayout computeLayout() const;
    [[nodiscard]] float sinceMs(Clock::time_point then) const noexcept;
    [[nodiscard]] double nowMs() const noexcept;
    [[nodiscard]] float scroll() const noexcept;
    /// How far a Paged grid stands off its page: the drag, or what is left of it settling.
    [[nodiscard]] float pageShift() const noexcept;
    void relayout();
    /// Moves the list's focus a row up or down.
    bool moveList(gpu2d::ui::Direction direction);
    /// Turns a Paged grid to `page`, focusing the same row's first or last slot there; reports
    /// whether it turned.
    bool focusPage(int page);
    /// Whether the focused tile stands in its page's first column (`dx` < 0) or last.
    [[nodiscard]] bool atPageEdge(int dx) const;
    /// The list, laid out at the eased focus.
    [[nodiscard]] ListLayout listLayout() const;
    /// A tile's name, and the line under it in a list row: a game's store and where else it is,
    /// a folder's caption.
    [[nodiscard]] static std::string titleOf(const Tile& tile);
    [[nodiscard]] static std::string noteOf(const Tile& tile);
    /// The focused tile's lines in the list's details pane.
    [[nodiscard]] static std::vector<std::string> detailsOf(const Tile& tile);
    /// How far the entrance has run for a tile `distance` from the focus, or 1 when none runs.
    [[nodiscard]] float listAlpha(int distance) const noexcept;
    [[nodiscard]] TileVisual visualFor(std::size_t slot, const Rect& rect) const;
    /// Points focus at `index`, restarting the focus scale and bringing it into view.
    void focusOn(std::size_t index, int dx);
    /// Puts the focus on `index` with its page or scroll there at once.
    void restFocus(std::size_t index);
    void startEntrance();
    void drawGrid(Canvas& canvas, Colour ring);
    /// The list's rows, scroll bar and the focused tile's details pane, or the loading spinner.
    void drawList(gpu2d::ui::Painter& painter);
    /// The spinner of a library still loading, `cell` being a tile's size, alone in the middle.
    void drawLibraryLoading(Canvas& canvas, float cell) const;

    HomeLayout layout_;
    GridFocus focus_;
    motion::ScrollEaser scroller_;
    /// Where the list's focus has eased to, in tiles.
    motion::VisualIndexEaser listFocus_;
    TilePainter tilePainter_;
    /// The tiles but the focused one, as last drawn, and what they were.
    gpu2d::Layer still_;
    std::uint64_t stillPrint_{0};
    bool stillStale_{true};
    /// The focused tile without its ring, which turns every frame.
    gpu2d::Layer focusedBody_;
    std::uint64_t focusedPrint_{0};
    ListPainter listPainter_;
    PagePillPainter pillPainter_;
    PageArrowPainter arrowPainter_;

    Clock::time_point now_{Clock::now()};
    Clock::time_point lastTick_{now_};
    Clock::time_point focusAt_{now_};
    std::optional<Clock::time_point> pressAt_;
    std::size_t pressIndex_{};
    std::optional<Clock::time_point> entranceAt_;
    /// A Paged grid's offset from its page while dragged or as a set page turns, and when it was
    /// let go to settle.
    float dragShift_{};
    bool dragging_{false};
    /// How far the finger has gone in this drag.
    float dragged_{};
    Clock::time_point settleAt_{};
    /// The drag along the list not yet a whole row.
    float listDrag_{};

    config::HomeMode mode_;
    Frame frame_;
    theme::InterfaceTheme tokens_;
    library::Section section_{library::Section::Home};
    int page_{};
    int entranceFirstStep_{};
    int entranceSpread_{};
    int iconSize_{defaultIconLevel};
    bool entrancePending_{false};
    bool pageControls_{true};
};

} // namespace opensu::ui
