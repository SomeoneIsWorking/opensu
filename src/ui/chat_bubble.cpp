#include "chat_bubble.hpp"

#include <algorithm>
#include <utility>

namespace opensu::ui {
namespace {

namespace tk = gpu2d::ui;

/// Of the conversation's width.
constexpr float widest = 0.75f;
constexpr float waitingAlpha = 0.55f;
constexpr float roundDp = 18.0f;

} // namespace

tk::Label& ChatBubble::words(const tk::Theme& theme, std::string text) {
    tk::Label& label = add<tk::Label>(std::move(text), tk::TextRole::Body, true);
    label.colour(side_ == ChatSide::Mine ? theme.colours.onAccent : theme.colours.ink);
    return label;
}

tk::Size ChatBubble::measure(tk::LayoutContext& context, float maxWidth) {
    return {maxWidth, Column::measure(context, maxWidth * widest).height};
}

void ChatBubble::arrange(tk::LayoutContext& context, const gpu2d::Rect& frame) {
    // Rounded up, so that the text wraps as it was measured.
    const float width =
        std::min(frame.width, Column::measure(context, frame.width * widest).width + 1.0f);
    const float x = side_ == ChatSide::Mine ? frame.right() - width : frame.x;
    Column::arrange(context, gpu2d::Rect{x, frame.y, width, frame.height});
}

void ChatBubble::paint(tk::Painter& painter) const {
    const tk::Theme& theme = painter.theme;
    const float before = painter.alpha;
    painter.alpha *= waiting_ ? waitingAlpha : 1.0f;
    const float radius = std::min(frame_.height * 0.5f, theme.px(roundDp));
    if (side_ == ChatSide::Mine) {
        painter.canvas.fillRoundRect(frame_, radius, painter.fade(theme.accentAcross(frame_)));
    } else {
        painter.canvas.fillRoundRect(frame_, radius, painter.fade(theme.colours.surface));
    }
    Column::paint(painter);
    painter.alpha = before;
}

void ChatBubble::print(tk::PrintContext& context) const {
    context.out.add(side_ == ChatSide::Mine);
    context.out.add(waiting_);
    Column::print(context);
}

} // namespace opensu::ui
