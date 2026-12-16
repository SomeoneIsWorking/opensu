// rail_layout — Library's XMB and Carousel layouts: one row or column of tiles in which the
// focused tile is larger, laid out for a focus position that moves continuously (iiSU `e39` for the
// vertical path, `lz3` for the horizontal one; navigation.md §2.2); and Home's list with details,
// a column of even rows beside the focused game's pane. Pure arithmetic: nothing here draws.
#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

#include "home_layout.hpp"
#include "icon_size.hpp"

namespace opensu::ui {

/// What a rail is laid out from. A layout places only the tiles reaching the canvas and half a
/// canvas beyond it each way (so artwork is ready before a tile scrolls in); its cost follows the
/// canvas, not the tile count.
struct RailInput {
    float width{};
    float height{};
    /// How many tiles the rail holds.
    std::size_t count{};
    /// A tile's art aspect (width over height); 1 for a tile with no art. Asked only of the tiles
    /// the layout places.
    std::function<float(std::size_t)> aspect;
    /// The focus position in tiles, fractional while it moves; clamped to the tiles.
    float focus{};
    /// iiSU's icon size level, 1 to 20 (`xmbIconSizeLevel`, default 9).
    int iconLevel{defaultIconLevel};
    /// Pixels per dp, which sizes what iiSU gives in dp: the titles and the left column.
    float dp{1.0f};
    /// Pixels the shell's chrome takes at each edge; only the list keeps clear of them.
    float topInset{};
    float bottomInset{};
    float leftInset{};
    float rightInset{};
};

/// The tile under the point, given the drawn rectangles of the tiles from `first` on: the tiles
/// nearest `focus` are drawn last, so they are on top.
[[nodiscard]] std::optional<std::size_t>
railTileAt(const std::vector<Rect>& tiles, std::size_t first, float focus, float x, float y);

/// The vertical XMB: a column at the left edge, centred vertically (iiSU `e39`).
class XmbLayout {
  public:
    explicit XmbLayout(const RailInput& input);

    /// Distance of the column's left edge from the canvas's.
    [[nodiscard]] float leftMargin() const noexcept {
        return leftMargin_;
    }
    [[nodiscard]] float focusedSize() const noexcept {
        return focusedSize_;
    }
    [[nodiscard]] float unfocusedSize() const noexcept {
        return unfocusedSize_;
    }
    [[nodiscard]] float gap() const noexcept {
        return gap_;
    }
    [[nodiscard]] float centreY() const noexcept {
        return centreY_;
    }
    /// A tile's side before its aspect: `smoothstep` between the two sizes by its distance from
    /// the focus.
    [[nodiscard]] float sizeOf(std::size_t index) const noexcept;
    /// The placed tiles' rectangles, in tile order from `first()`.
    [[nodiscard]] const std::vector<Rect>& rects() const noexcept {
        return rects_;
    }
    /// The index of the first placed tile.
    [[nodiscard]] std::size_t first() const noexcept {
        return first_;
    }

    /// Pixels per dp the layout was made for.
    [[nodiscard]] float dp() const noexcept {
        return dp_;
    }
    /// The left column's section icon, centred on the centre line (navigation.md §5.3).
    [[nodiscard]] const Rect& sectionIcon() const noexcept {
        return sectionIcon_;
    }
    /// Where the console card stands in place of the icon inside a console (§5.4).
    [[nodiscard]] const Rect& headerCard() const noexcept {
        return headerCard_;
    }
    /// The centre of the marker that points from the column at the focused tile.
    [[nodiscard]] float markerX() const noexcept {
        return markerX_;
    }
    /// Where the focused tile's title starts, and the y its capitals' tops stand at.
    [[nodiscard]] float titleLeft() const noexcept {
        return titleLeft_;
    }
    [[nodiscard]] float titleCapTop() const noexcept {
        return titleCapTop_;
    }
    /// The title's capital height in pixels.
    [[nodiscard]] float titleCapHeight() const noexcept {
        return titleCapHeight_;
    }
    /// The scroll bar's track: down the canvas's right edge.
    [[nodiscard]] const Rect& scrollTrack() const noexcept {
        return scrollTrack_;
    }

  private:
    float focus_{};
    float dp_{1.0f};
    float leftMargin_{};
    float markerX_{};
    float titleLeft_{};
    float titleCapTop_{};
    float titleCapHeight_{};
    Rect sectionIcon_;
    Rect headerCard_;
    Rect scrollTrack_;
    float focusedSize_{};
    float unfocusedSize_{};
    float gap_{};
    float centreY_{};
    std::size_t first_{};
    std::vector<Rect> rects_;
};

/// The Carousel (horizontal XMB): a row centred on the focused tile, standing on a baseline low on
/// the canvas (iiSU `lz3`).
class CarouselLayout {
  public:
    explicit CarouselLayout(const RailInput& input);

    [[nodiscard]] float centreX() const noexcept {
        return centreX_;
    }
    /// The y the tiles' bottoms stand on.
    [[nodiscard]] float baselineY() const noexcept {
        return baselineY_;
    }
    [[nodiscard]] float focusedSize() const noexcept {
        return focusedSize_;
    }
    [[nodiscard]] float unfocusedSize() const noexcept {
        return unfocusedSize_;
    }
    [[nodiscard]] float gap() const noexcept {
        return gap_;
    }
    [[nodiscard]] float sizeOf(std::size_t index) const noexcept;
    [[nodiscard]] const std::vector<Rect>& rects() const noexcept {
        return rects_;
    }
    [[nodiscard]] std::size_t first() const noexcept {
        return first_;
    }

    [[nodiscard]] float dp() const noexcept {
        return dp_;
    }
    /// The focused tile's title is centred on `centreX` with its capitals' tops at this y, and the
    /// marker under a focused game stands at `markerY` (navigation.md §5.3, §5.4).
    [[nodiscard]] float titleCapTop() const noexcept {
        return titleCapTop_;
    }
    [[nodiscard]] float titleCapHeight() const noexcept {
        return titleCapHeight_;
    }
    [[nodiscard]] float markerY() const noexcept {
        return markerY_;
    }
    /// The scroll bar's track: across the middle of the canvas, under the marker.
    [[nodiscard]] const Rect& scrollTrack() const noexcept {
        return scrollTrack_;
    }

    /// The widest and narrowest a tile's slot is, as a multiple of its height (iiSU `w70.U`).
    static constexpr float narrowestSlot = 0.55f;
    static constexpr float widestSlot = 2.5f;

  private:
    float focus_{};
    float dp_{1.0f};
    float centreX_{};
    float baselineY_{};
    float titleCapTop_{};
    float titleCapHeight_{};
    float markerY_{};
    Rect scrollTrack_;
    float focusedSize_{};
    float unfocusedSize_{};
    float gap_{};
    std::size_t first_{};
    std::vector<Rect> rects_;
};

/// Home's list with details: even rows down the left of the band between the bars, scrolled so
/// the focused row stands two fifths of the way down once there are rows above it, and the pane
/// right of them where the focused game's details stand.
class ListLayout {
  public:
    explicit ListLayout(const RailInput& input);

    /// The placed rows' rectangles, in tile order from `first()`.
    [[nodiscard]] const std::vector<Rect>& rects() const noexcept {
        return rects_;
    }
    [[nodiscard]] std::size_t first() const noexcept {
        return first_;
    }
    /// The square a row's art stands in, at its left.
    [[nodiscard]] static Rect artOf(const Rect& row) noexcept;
    /// The column the rows show in; a row past it is cut there.
    [[nodiscard]] const Rect& column() const noexcept {
        return column_;
    }
    /// Where the focused game's details stand.
    [[nodiscard]] const Rect& details() const noexcept {
        return details_;
    }
    [[nodiscard]] const Rect& scrollTrack() const noexcept {
        return scrollTrack_;
    }
    [[nodiscard]] float rowHeight() const noexcept {
        return rowHeight_;
    }
    [[nodiscard]] float pitch() const noexcept {
        return rowHeight_ + gap_;
    }
    [[nodiscard]] float dp() const noexcept {
        return dp_;
    }

  private:
    float dp_{1.0f};
    float rowHeight_{};
    float gap_{};
    Rect column_;
    Rect details_;
    Rect scrollTrack_;
    std::size_t first_{};
    std::vector<Rect> rects_;
};

} // namespace opensu::ui
