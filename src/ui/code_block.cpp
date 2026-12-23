#include "code_block.hpp"

#include <algorithm>

#include "gpu2d/ui/layout.hpp"

namespace opensu::ui {
namespace {

/// How much larger than body text a code is drawn, and its lines' distance in its own size.
constexpr float sizeOverBody = 1.35f;
constexpr float lineStep = 1.4f;

} // namespace

CodeBlock::CodeBlock(gpu2d::ui::Typesetter& face, std::string_view spaced) : face_{face} {
    std::size_t groups = 0;
    std::size_t from = 0;
    for (std::size_t at = 0; at < spaced.size(); ++at) {
        if (spaced[at] == ' ' && ++groups % groupsPerLine == 0) {
            lines_.emplace_back(spaced.substr(from, at - from));
            from = at + 1;
        }
    }
    if (from < spaced.size()) {
        lines_.emplace_back(spaced.substr(from));
    }
}

gpu2d::ui::Size CodeBlock::measure(gpu2d::ui::LayoutContext& context, float maxWidth) {
    size_ = context.theme.px(context.theme.type.body * sizeOverBody);
    float widest = 0.0f;
    for (const std::string& line : lines_) {
        widest = std::max(widest, face_.measure(line, size_));
    }
    if (widest > maxWidth) {
        size_ *= maxWidth / widest;
    }
    return gpu2d::ui::Size{maxWidth, static_cast<float>(lines_.size()) * lineStep * size_};
}

void CodeBlock::paint(gpu2d::ui::Painter& painter) const {
    float y = frame_.y + lineStep * size_ * 0.5f;
    for (const std::string& line : lines_) {
        face_.drawCentred(painter.canvas, line, gpu2d::Point{frame_.x, y}, size_,
                          painter.fade(painter.theme.colours.ink));
        y += lineStep * size_;
    }
}

void CodeBlock::print(gpu2d::ui::PrintContext& context) const {
    for (const std::string& line : lines_) {
        context.out.add(std::string_view{line});
    }
    Widget::print(context);
}

} // namespace opensu::ui
