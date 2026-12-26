#include "status_marks.hpp"

#include <algorithm>
#include <string_view>

#include "icon_widgets.hpp"

namespace opensu::ui {
namespace {

namespace tk = gpu2d::ui;

/// The icons' sides against the words' size.
constexpr float wifiShare = 1.4f;
constexpr float batteryShare = 1.5f;
constexpr float gapShare = 0.45f;
/// The signal from which the icon's inner, middle and outer arcs are filled.
constexpr int fairFrom = 25;
constexpr int goodFrom = 50;
constexpr int fullFrom = 75;

} // namespace

Icon wifiIcon(std::optional<int> percent) noexcept {
    if (!percent || *percent >= fullFrom) {
        return Icon::QuickNetwork;
    }
    if (*percent >= goodFrom) {
        return Icon::WifiGood;
    }
    return *percent >= fairFrom ? Icon::WifiFair : Icon::WifiWeak;
}

StatusLine StatusMarks::line(const tk::Theme& theme) noexcept {
    const float size = theme.px(theme.type.caption);
    return StatusLine{.size = size, .battery = size * batteryShare, .gap = size * gapShare};
}

std::string StatusMarks::signal() const {
    if (!shown_.wifiPercent || !shown_.wifi || !shown_.wifi->percent) {
        return {};
    }
    return std::to_string(*shown_.wifi->percent) + "%";
}

tk::Size StatusMarks::measure(tk::LayoutContext& context, float maxWidth) {
    const StatusLine words = line(context.theme);
    float width = words.width(context.text, shown_.status);
    if (shown_.wifi) {
        width += words.size * wifiShare + words.gap;
        if (const std::string percent = signal(); !percent.empty()) {
            width += context.text.measure(percent, words.size) + words.gap;
        }
    }
    return tk::Size{std::min(maxWidth, width),
                    std::max(context.text.lineHeight(words.size), words.size * batteryShare)};
}

void StatusMarks::paint(tk::Painter& painter) const {
    const tk::Theme& theme = painter.theme;
    const StatusLine words = line(theme);
    const float middle = frame().y + frame().height * 0.5f;
    float x = frame().x;
    if (shown_.wifi) {
        if (const std::string percent = signal(); !percent.empty()) {
            painter.label(percent, gpu2d::Point{x, middle}, theme.type.caption, theme.colours.ink);
            x += painter.text.measure(percent, words.size) + words.gap;
        }
        const float side = words.size * wifiShare;
        const gpu2d::Rect box{x, middle - side * 0.5f, side, side};
        // The whole icon faint, what the signal reaches over it.
        iconMark(images_, Icon::QuickNetwork).paint(painter, box, theme.colours.track);
        iconMark(images_, shown_.wifi->connected ? wifiIcon(shown_.wifi->percent) : Icon::WifiOff)
            .paint(painter, box, theme.colours.ink);
        x += side + words.gap;
    }
    words.paint(painter.canvas, painter.text, shown_.status, gpu2d::Point{x, middle},
                painter.fade(theme.colours.ink));
}

void StatusMarks::print(tk::PrintContext& context) const {
    context.out.add(std::string_view{shown_.status.clock});
    context.out.add(shown_.status.battery ? shown_.status.battery->percent : -1);
    context.out.add(shown_.status.battery && shown_.status.battery->charging);
    context.out.add(shown_.wifi ? shown_.wifi->percent.value_or(-1) : -2);
    context.out.add(shown_.wifi && shown_.wifi->connected);
    context.out.add(shown_.wifiPercent);
    Widget::print(context);
}

} // namespace opensu::ui
