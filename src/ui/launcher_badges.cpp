#include "launcher_badges.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <string>

#include "progress_spinner.hpp"
#include "round_shape.hpp"

namespace opensu::ui {
namespace {

/// Shares of the glass's ink: the hover fill, a badge that cannot be used, the progress track.
constexpr float hoverShare = 0.12f;
constexpr float unusableShare = 0.55f;
constexpr float trackShare = 0.14f;
/// The rim that cuts a dot or a bubble out of the logo, on light glass and on dark.
constexpr Colour lightRim{0xFF, 0xFF, 0xFF, 235};
constexpr Colour darkRim{0x1D, 0x1D, 0x1D, 235};
constexpr Colour dotReady{0x3D, 0xDC, 0x84, 255};
constexpr Colour dotWorking{0xF2, 0xB1, 0x34, 255};
constexpr Colour dotFailed{0xE0, 0x4F, 0x5F, 255};
// iiSU xe4.h's blue, the focus ring's.
constexpr Colour progressInk{0x2C, 0x88, 0xFF, 255};
constexpr Colour countInk{0xFF, 0xFF, 0xFF, 255};
/// The most a bubble counts; more reads as this with a plus.
constexpr std::size_t countShown = 9;

Colour dotFor(ServiceState state) noexcept {
    if (state == ServiceState::Starting) {
        return dotWorking;
    }
    if (state == ServiceState::Failed || state == ServiceState::Blocked) {
        return dotFailed;
    }
    return dotReady;
}

} // namespace

void LauncherBadgePainter::paint(Canvas& canvas, std::span<const LauncherBadge> badges,
                                 const BadgeRow& row, const GlassLook& look) {
    std::size_t cell = 0;
    for (const LauncherBadge& badge : badges) {
        if (badge.state == ServiceState::Hidden || cell >= row.cells.size()) {
            continue;
        }
        paintOne(canvas, badge, row, look, cell++);
    }
}

void LauncherBadgePainter::paintOne(Canvas& canvas, const LauncherBadge& badge, const BadgeRow& row,
                                    const GlassLook& look, std::size_t index) {
    const Rect& cell = row.cells[index];
    const Point centre{cell.centreX(), cell.centreY()};
    const float diameter = cell.width;
    const double seconds = row.seconds;
    const float radius = diameter * 0.5f;
    const float line = std::max(diameter * 0.07f, 1.5f);
    // The ring sits just outside the circle, where iiSU's bell carries its spinner.
    const float ringRadius = radius + line * 1.4f;
    if (badge.progress) {
        const float sweep = static_cast<float>(std::clamp(*badge.progress, 0.0, 1.0)) * 360.0f;
        const float inner = ringRadius - line * 0.5f;
        const float outer = ringRadius + line * 0.5f;
        canvas.ring(gpu2d::Ring{.centre = centre,
                                .inner = inner,
                                .outer = outer,
                                .startDegrees = 0.0f,
                                .endDegrees = 360.0f},
                    withAlpha(look.ink, trackShare));
        canvas.ring(gpu2d::Ring{.centre = centre,
                                .inner = inner,
                                .outer = outer,
                                .startDegrees = -90.0f,
                                .endDegrees = -90.0f + sweep},
                    progressInk);
    } else if (badge.state == ServiceState::Starting) {
        drawSpinner(canvas, centre, ringRadius * 2.0f, line, dotWorking, seconds);
    }

    if (row.hovered == index) {
        canvas.fillCircle(centre, ringRadius + line, withAlpha(look.ink, hoverShare));
    }

    const bool usable = badge.state == ServiceState::Ready || badge.state == ServiceState::Starting;
    const int pixels = std::max(static_cast<int>(std::lround(diameter * 0.9f)), 1);
    if (const gpu2d::Texture* mark = icons_.mask(badge.icon, pixels)) {
        const auto side = static_cast<float>(pixels);
        canvas.image(mark->view(), wholeOf(*mark),
                     gpu2d::Rect{std::round(centre.x - side * 0.5f),
                                 std::round(centre.y - side * 0.5f), side, side},
                     withAlpha(look.ink, usable ? 1.0f : unusableShare));
    }

    // A presence dot on the logo's lower right, cut out of it by a rim.
    const float dot = diameter * 0.2f;
    const float along = radius * std::numbers::sqrt2_v<float> * 0.62f;
    const Point at{centre.x + along, centre.y + along};
    canvas.fillCircle(at, dot + line * 0.8f, look.dark ? darkRim : lightRim);
    canvas.fillCircle(at, dot, dotFor(badge.state));

    if (badge.count == 0) {
        return;
    }
    // The count on the logo's upper right, in the progress ring's blue.
    const std::string count =
        badge.count > countShown ? std::to_string(countShown) + "+" : std::to_string(badge.count);
    const float textSize = diameter * 0.42f;
    const float bubble = std::max(diameter * 0.3f, text_.measure(count, textSize) * 0.5f + line);
    const Point top{centre.x + along, centre.y - along};
    canvas.fillCircle(top, bubble + line * 0.8f, look.dark ? darkRim : lightRim);
    canvas.fillCircle(top, bubble, progressInk);
    text_.drawCentred(canvas, count, Point{top.x - text_.measure(count, textSize) * 0.5f, top.y},
                      textSize, countInk);
}

} // namespace opensu::ui
