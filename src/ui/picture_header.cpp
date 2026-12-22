#include "picture_header.hpp"

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/text_fit.hpp"

#include <algorithm>
#include <string_view>

#include "round_shape.hpp"
#include "tile_painter.hpp"

namespace opensu::ui {
namespace {

constexpr float heightDp = 100.0f;
/// How far down the shade begins, as a share of the height, and how dark it is at the foot.
constexpr float shadeFrom = 0.25f;
constexpr Colour shade{0, 0, 0, 0xC0};

} // namespace

gpu2d::ui::Size PictureHeader::measure(gpu2d::ui::LayoutContext& context, float maxWidth) {
    return gpu2d::ui::Size{maxWidth, context.theme.px(heightDp)};
}

void PictureHeader::paint(gpu2d::ui::Painter& painter) const {
    const gpu2d::ui::Theme& theme = painter.theme;
    const float radius = gpu2d::ui::cardRadius(theme);
    const Rect frame{frame_.x, frame_.y, frame_.width, frame_.height};
    // The lower corners fall outside the frame, where the card goes on.
    const Rect body{frame.x, frame.y, frame.width, frame.height + radius};
    const gpu2d::Texture* picture = images_.find(picture_);
    {
        const ScopedClip clip{painter.canvas, frame};
        if (picture != nullptr) {
            drawTextureRound(painter.canvas, RoundRect{body, radius}, picture->view(),
                             coverSource(static_cast<float>(picture->width()),
                                         static_cast<float>(picture->height()), body),
                             painter.fade(white));
            const gpu2d::Rect foot{frame.x, frame.y + frame.height * shadeFrom, frame.width,
                                   frame.height * (1.0f - shadeFrom)};
            painter.canvas.fillRoundRect(
                foot, 0.0f,
                painter.fade(gpu2d::Gradient{.from = withAlpha(shade, 0.0f),
                                             .to = shade,
                                             .start = Point{foot.x, foot.y},
                                             .end = Point{foot.x, foot.bottom()}}));
        } else {
            painter.canvas.fillRoundRect(onCanvas(body), radius,
                                         painter.fade(theme.focusAcross(onCanvas(body))));
        }
    }
    const float pad = theme.px(theme.spacing.pad);
    const float size = theme.px(theme.type.heading);
    painter.label(
        gpu2d::ui::fitted(painter.text, title_, std::max(0.0f, frame.width - 2.0f * pad), size),
        Point{frame.x + pad, frame.bottom() - pad * 0.5f - size * 0.5f}, theme.type.heading,
        picture != nullptr ? white : theme.onFocus());
}

void PictureHeader::print(gpu2d::ui::PrintContext& context) const {
    context.out.add(std::string_view{title_});
    context.out.add(std::string_view{picture_.native()});
    context.out.add(images_.find(picture_));
    Widget::print(context);
}

} // namespace opensu::ui
