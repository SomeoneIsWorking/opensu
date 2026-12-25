#include "tile_geometry.hpp"

#include <algorithm>
#include <cmath>

namespace opensu::ui {
namespace {

// Art is cropped to its cell while the crop keeps this share of it, else stands whole inside this
// margin, a share of the cell's short side.
constexpr float leastCropped = 0.75f;
constexpr float wholeArtMargin = 0.06f;
// A cover fills its tile while about two thirds of it stay in view: a square in a 2:3 tile does.
constexpr float leastCoverShown = 0.66f;

// Measured on iiSU's 1024 px border sprites: 26 px stroke, 80 px outer and tab corners,
// 180 px tab.
constexpr float spriteSize = 1024.0f;
constexpr float spriteStroke = 26.0f;
constexpr float spriteCorner = 80.0f;
constexpr float spriteTab = 180.0f;
// iiSU border_pack.json roundRadiusPct 6.25; g24.e clips art at max(pct, 9).
constexpr float packRoundRadiusPct = 6.25f;
constexpr float artMinRadiusPct = 9.0f;
// g24.e: the logo's square sits at 45/1024 with side 90/1024, the tab's centre.
constexpr float spriteGlyphOffset = 45.0f;
constexpr float spriteGlyphSide = 90.0f;

// openSU's own: a badge is 15% of the content's short side, 5% from its corner.
constexpr float badgeSide = 0.15f;
constexpr float badgeMargin = 0.05f;

float cornerFor(float side, float dp) noexcept {
    return std::max(4.0f * dp, std::ceil(0.068f * side));
}

Rect inset(const Rect& rect, float by) noexcept {
    return Rect{rect.x + by, rect.y + by, std::max(rect.width - by * 2.0f, 0.0f),
                std::max(rect.height - by * 2.0f, 0.0f)};
}

/// How much of an image `aspect` wide over its height is left once it is cut to `target`'s shape.
float shareLeft(float aspect, const Rect& target) noexcept {
    const float shape = target.width / target.height;
    return std::min(aspect, shape) / std::max(aspect, shape);
}

/// The largest box `aspect` wide over its height in the middle of `room`.
Rect largestIn(const Rect& room, float aspect) noexcept {
    const float width = std::min(room.width, room.height * aspect);
    const float height = width / aspect;
    return Rect{room.centreX() - width * 0.5f, room.centreY() - height * 0.5f, width, height};
}

} // namespace

TileGeometry tileGeometry(const Rect& rect, float cell, float dp) noexcept {
    const float shortSide = std::min(rect.width, rect.height);
    TileGeometry out;
    out.outer = rect;
    out.dp = dp;
    out.frameWidth = std::clamp(0.05f * shortSide, 1.5f * dp, 9.0f * dp);
    const float thick = std::clamp(0.115f * shortSide, 1.5f * dp, 9.0f * dp);
    out.contentRadius =
        std::min(cornerFor(cell, dp), std::max(4.0f * dp, (cell - 2.0f * thick) / 2.0f - 1.0f));
    out.outerRadius = std::min(thick + out.contentRadius, std::max(6.0f * dp, cell / 2.0f - 1.0f));
    out.content = inset(rect, out.frameWidth);
    out.outerStroke = std::max(1.0f, std::min(2.25f * dp, 0.25f * out.frameWidth));
    out.innerShadowWidth = out.frameWidth;
    return out;
}

Rect outerForContent(const Rect& content, float dp) noexcept {
    // The chrome's width depends on the size it surrounds, so the answer is found by iterating; the
    // width is capped, and the iteration settles at once for any tile but a tiny one.
    Rect outer = content;
    for (int pass = 0; pass < 4; ++pass) {
        outer = inset(content,
                      -tileGeometry(outer, std::min(outer.width, outer.height), dp).frameWidth);
    }
    return outer;
}

Rect artBox(float aspect, const Rect& content) noexcept {
    if (aspect <= 0.0f || content.height <= 0.0f || shareLeft(aspect, content) >= leastCropped) {
        return content;
    }
    return largestIn(inset(content, std::min(content.width, content.height) * wholeArtMargin),
                     aspect);
}

Rect coverBox(float aspect, const Rect& tile) noexcept {
    if (aspect <= 0.0f || tile.height <= 0.0f || shareLeft(aspect, tile) >= leastCoverShown) {
        return tile;
    }
    return largestIn(tile, aspect);
}

FrameGeometry frameGeometry(const Rect& rect) noexcept {
    const float side = std::min(rect.width, rect.height);
    const float scale = side / spriteSize;
    return FrameGeometry{
        spriteStroke * scale,
        spriteCorner * scale,
        spriteTab * scale,
        spriteCorner * scale,
        side * std::max(packRoundRadiusPct, artMinRadiusPct) / 100.0f,
        Rect{rect.x + spriteGlyphOffset * scale, rect.y + spriteGlyphOffset * scale,
             spriteGlyphSide * scale, spriteGlyphSide * scale},
    };
}

Rect runnerBadge(const Rect& content) noexcept {
    const float side = std::min(content.width, content.height);
    const float badge = side * badgeSide;
    const float margin = side * badgeMargin;
    return Rect{content.right() - margin - badge, content.bottom() - margin - badge, badge, badge};
}

Rect playingBadge(const Rect& content) noexcept {
    const float side = std::min(content.width, content.height);
    const float badge = side * badgeSide;
    const float margin = side * badgeMargin;
    return Rect{content.x + margin, content.y + margin, badge, badge};
}

Rect updateBadge(const Rect& content) noexcept {
    const float side = std::min(content.width, content.height);
    const float badge = side * badgeSide;
    const float margin = side * badgeMargin;
    return Rect{content.right() - margin - badge, content.y + margin, badge, badge};
}

} // namespace opensu::ui
