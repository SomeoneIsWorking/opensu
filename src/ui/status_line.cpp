#include "status_line.hpp"

#include <string>

#include "battery_painter.hpp"

namespace opensu::ui {
namespace {

std::string chargeOf(const device::BatteryStatus& battery) {
    return std::to_string(battery.percent) + "%";
}

} // namespace

float StatusLine::width(gpu2d::ui::Typesetter& text, const HomeStyle::Status& status) const {
    float width = text.measure(status.clock, size);
    if (status.battery) {
        width += battery + gap;
        if (percent) {
            width += text.measure(chargeOf(*status.battery), size) + gap;
        }
    }
    return width;
}

void StatusLine::paint(Canvas& canvas, gpu2d::ui::Typesetter& text, const HomeStyle::Status& status,
                       Point start, Colour ink) const {
    const float top = start.y - text.lineHeight(size) * 0.5f;
    float x = start.x;
    if (status.battery) {
        if (percent) {
            const std::string charge = chargeOf(*status.battery);
            text.draw(canvas, charge, Point{x, top}, size, ink);
            x += text.measure(charge, size) + gap;
        }
        drawBattery(canvas, x, start.y, battery, *status.battery, ink);
        x += battery + gap;
    }
    text.draw(canvas, status.clock, Point{x, top}, size, ink);
}

} // namespace opensu::ui
