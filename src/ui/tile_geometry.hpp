// tile_geometry — the rectangles and radii one grid tile is drawn with.
//
// iiSU tj2.V (GridTileGeometry) and the border pack's sprite proportions.
#pragma once

#include <array>
#include <cstddef>

#include "home_layout.hpp"

namespace opensu::ui {

/// iiSU ux2 GridTileGeometry.
struct TileGeometry {
    Rect outer;
    Rect content;
    float frameWidth{};
    float outerRadius{};
    float contentRadius{};
    float outerStroke{};
    float innerShadowWidth{};
    /// Pixels per dp, for what is drawn on it.
    float dp{1.0f};
};

/// The geometry of a tile at `rect` in a grid whose cell's short side is `cell`, at `dp` pixels
/// per dp.
[[nodiscard]] TileGeometry tileGeometry(const Rect& rect, float cell, float dp) noexcept;

/// The rectangle to give `tileGeometry` so that its content, where the platform frame's edge shows,
/// is `content`. The list lays tiles out by the slot their frame fills, not by the chrome around
/// it.
[[nodiscard]] Rect outerForContent(const Rect& content, float dp) noexcept;

/// Where art `aspect` wide over its height stands in `content`: all of it, or, when a crop would
/// cut away more than a quarter, the largest box of the art's shape inside a margin.
[[nodiscard]] Rect artBox(float aspect, const Rect& content) noexcept;

/// Where a cover `aspect` wide over its height stands in `tile` of a style of plain covers: all of
/// it, or, when filling it would cut away more than about a third, the largest box of its shape.
[[nodiscard]] Rect coverBox(float aspect, const Rect& tile) noexcept;

/// A platform frame's proportions on its 1024 px sprite (iiSU assets/borders/*.png).
struct FrameGeometry {
    float stroke{};
    float outerRadius{};
    float tab{};
    float tabRadius{};
    /// iiSU g24.e: art is clipped at max(roundRadiusPct, 9)% of the short side.
    float artRadius{};
    /// iiSU g24.e: the square a console glyph is drawn in, centred in the tab.
    Rect glyph;
};

/// Where a game tile's runner mark sits (`runnerIcon`): a round badge in the content's
/// bottom-right corner.
[[nodiscard]] Rect runnerBadge(const Rect& content) noexcept;

/// Where a game tile's update badge sits: a runner badge's disc in the content's top-right corner.
[[nodiscard]] Rect updateBadge(const Rect& content) noexcept;

/// Where a game tile's playing mark sits: a runner badge's disc in the content's top-left corner.
[[nodiscard]] Rect playingBadge(const Rect& content) noexcept;

/// The platform frame for a composition rectangle.
[[nodiscard]] FrameGeometry frameGeometry(const Rect& rect) noexcept;

} // namespace opensu::ui
