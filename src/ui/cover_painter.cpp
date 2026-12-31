#include "cover_painter.hpp"

#include <algorithm>
#include <variant>

#include "interface_theme.hpp"
#include "progress_spinner.hpp"
#include "theme/contrast.hpp"
#include "tile_content.hpp"
#include "tile_geometry.hpp"

namespace opensu::ui {
namespace {

constexpr float absentDim = 0.50f;
constexpr float backdropShare = 0.35f;
constexpr float placeholderFill = 0.08f;
constexpr float lightPlaceholder = 0.45f;

void fill(Canvas& canvas, const RoundRect& shape, Colour colour) {
    fillRoundRect(canvas, shape, [colour](Point, float) {
        return colour;
    });
}

bool darkUnder(const CoverPainter::Look& look) noexcept {
    return theme::luminance(tokenOf(look.ground)) < 0.5f;
}

/// A card with no picture on it, seen against the ground.
Colour raised(const CoverPainter::Look& look) noexcept {
    return withAlpha(white, look.alpha * (darkUnder(look) ? placeholderFill : lightPlaceholder));
}

} // namespace

void CoverPainter::paint(Canvas& canvas, const Tile& tile, const Look& look) {
    const bool game = std::holds_alternative<library::Game>(tile.item);
    if (game && (tile.art() != nullptr || tile.awaitingArt())) {
        paintArt(canvas, tile, look);
        return;
    }
    TileVisual visual;
    visual.rect = outerForContent(look.shape.rect, look.dp);
    visual.dp = look.dp;
    visual.cell = std::min(visual.rect.width, visual.rect.height);
    visual.alpha = look.alpha;
    visual.selectionRing = false;
    visual.dark = darkUnder(look);
    visual.chrome = false;
    visual.corners = look.shape.radius;
    showTile(visual, tile);
    if (game) {
        // No badges here, as on the covers beside it.
        visual.runner.reset();
        visual.runnerPicture = nullptr;
        visual.runnerLetters = {};
        visual.update = false;
        visual.playing = false;
        visual.suspended = false;
        fill(canvas, look.shape, raised(look));
    }
    visual.seconds = look.seconds;
    tiles_.paint(canvas, visual);
}

void CoverPainter::paintArt(Canvas& canvas, const Tile& tile, const Look& look) const {
    const RoundRect& shape = look.shape;
    const gpu2d::Texture* art = tile.art();
    if (art == nullptr) {
        fill(canvas, shape, raised(look));
        drawCoverLoading(canvas, shape.rect, look.alpha, look.seconds);
        return;
    }
    const auto width = static_cast<float>(art->width());
    const auto height = static_cast<float>(art->height());
    gpu2d::TextureView view = art->view();
    view.filter = gpu2d::Filter::Linear;
    const bool blurred = behind_ == config::CoverBehind::Blurred;
    const Rect box =
        blurred ? artBox(width / height, shape.rect) : coverBox(width / height, shape.rect);
    if (box.width < shape.rect.width || box.height < shape.rect.height) {
        fill(canvas, shape, withAlpha(look.ground, look.alpha));
        if (blurred) {
            drawTextureRound(canvas, shape, view, coverSource(width, height, shape.rect),
                             withAlpha(white, look.alpha * backdropShare));
        } else {
            fill(canvas, shape, raised(look));
        }
        drawTextureRound(canvas, RoundRect{box, shape.radius * 0.5f}, view, wholeOf(*art),
                         withAlpha(white, look.alpha));
    } else {
        drawTextureRound(canvas, shape, view, coverSource(width, height, shape.rect),
                         withAlpha(white, look.alpha));
    }
    if (!std::get<library::Game>(tile.item).installed) {
        fill(canvas, shape, withAlpha(look.ground, look.alpha * absentDim));
    }
}

} // namespace opensu::ui
