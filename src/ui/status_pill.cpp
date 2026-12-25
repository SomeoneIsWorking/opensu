#include "status_pill.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

#include "battery_painter.hpp"
#include "round_shape.hpp"

namespace opensu::ui {
namespace {

// iiSU res/values/strings.xml status_separator_pipe.
constexpr const char* separator = "|";

} // namespace

void StatusPillPainter::paint(Canvas& canvas, const StatusPillView& view) {
    if (view.clock.empty() && !view.battery && view.badges.cells.empty()) {
        return;
    }
    const StatusPillMetrics& m = view.metrics;
    const float dp = view.dp;
    const Rect& body = view.body;
    glass_.paint(canvas, body, view.look.dark);
    paintLaunchers(canvas, view);
    const float centreY = body.centreY();
    // The text row (iiSU a32.p): clock | NN% battery.
    const float size = m.fontSize * dp;
    const float spacing = m.textSpacing * dp;
    const std::string clock{view.clock};
    const float icon = m.batteryIcon * dp;
    std::string percent;
    if (view.battery) {
        percent = std::to_string(view.battery->percent) + "%";
    }
    float pen = body.x + view.launcherColumn + m.paddingHorizontal * dp;
    // A theme may move the clock out of the pill; the battery then stands alone.
    if (!clock.empty()) {
        text_.drawCentred(canvas, clock, Point{pen, centreY}, size, view.look.ink);
        pen += text_.measure(clock, size) + spacing;
    }
    if (view.battery) {
        if (!clock.empty()) {
            text_.drawCentred(canvas, separator, Point{pen, centreY}, size, view.look.ink);
            pen += text_.measure(separator, size) + spacing;
        }
        text_.drawCentred(canvas, percent, Point{pen, centreY}, size, view.look.ink);
        pen += text_.measure(percent, size) + spacing;
        drawBattery(canvas, pen, centreY, icon, *view.battery, view.look.ink);
    }
}

float StatusPillPainter::rowWidth(const StatusPillMetrics& metrics, float dp,
                                  std::string_view clock,
                                  const std::optional<device::BatteryStatus>& battery) const {
    const float size = metrics.fontSize * dp;
    float width = text_.measure(clock, size);
    if (battery) {
        width += metrics.textSpacing * dp +
                 text_.measure(std::to_string(battery->percent) + "%", size) +
                 metrics.batteryIcon * dp;
        if (!clock.empty()) {
            width += metrics.textSpacing * dp * 2.0f + text_.measure(separator, size);
        }
    }
    return width;
}

void StatusPillPainter::paintLaunchers(Canvas& canvas, const StatusPillView& view) {
    if (view.badges.cells.empty()) {
        return;
    }
    badges_.paint(canvas, view.launchers, view.badges, view.look);
    // The divider parts the badges from the text row; a theme may leave that row empty.
    if (view.clock.empty() && !view.battery) {
        return;
    }
    const float height = view.body.height * 0.5f;
    canvas.line(Point{view.divider, view.body.centreY() - height * 0.5f},
                Point{view.divider, view.body.centreY() + height * 0.5f}, std::max(view.dp, 1.0f),
                withAlpha(view.look.ink, 70.0f / 255.0f));
}

} // namespace opensu::ui
