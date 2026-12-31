#include "image_view.hpp"

#include "gpu2d/ui/ground.hpp"

#include <algorithm>
#include <cmath>

#include "progress_spinner.hpp"
#include "round_shape.hpp"
#include "tile_painter.hpp"

namespace opensu::ui {
namespace {

/// How much of a backdrop picture shows through over the ground.
constexpr float backdropOpacity = 0.14f;
/// The stand-in's box over its card, its icon, and the icon's side against the box's width.
constexpr float standInBox = 0.10f;
constexpr float standInIcon = 0.45f;
constexpr float standInShare = 0.35f;

/// A header picture is shaded over this much of its width from the left, that strongly at the
/// edge, and fades into the ground from this far down.
constexpr float headerLeft = 0.6f;
constexpr float headerLeftShade = 0.7f;
constexpr float headerFadesAt = 0.45f;
/// Into how many strips across the fade is cut.
constexpr int headerStrips = 48;

gpu2d::Colour thinned(gpu2d::Colour colour, float share) noexcept {
    colour.a = static_cast<std::uint8_t>(static_cast<float>(colour.a) * share);
    return colour;
}

} // namespace

gpu2d::ui::Size ImageView::measure(gpu2d::ui::LayoutContext& context, float maxWidth) {
    if (const std::optional<float> height = fixedHeight()) {
        const float tall = context.theme.px(*height);
        return gpu2d::ui::Size{tall * aspect_, tall};
    }
    const float wide = fixedWidth() ? context.theme.px(*fixedWidth()) : maxWidth;
    return gpu2d::ui::Size{wide, wide / aspect_};
}

gpu2d::Rect ImageView::box(float width, float height) const noexcept {
    if (!whole_ || width <= 0.0f || height <= 0.0f) {
        return frame_;
    }
    const float scale = std::min(frame_.width / width, frame_.height / height);
    const float drawn = width * scale;
    float x = frame_.x;
    if (*whole_ == gpu2d::ui::Align::Centre) {
        x += (frame_.width - drawn) * 0.5f;
    } else if (*whole_ == gpu2d::ui::Align::End) {
        x += frame_.width - drawn;
    }
    return gpu2d::Rect{x, frame_.y, drawn, height * scale};
}

const gpu2d::Texture* standInMask(ScreenImages& images, Icon icon, float width) {
    return images.icon(icon, static_cast<int>(std::lround(width * standInShare)));
}

void paintStandIn(gpu2d::ui::Painter& painter, const gpu2d::Rect& box, const gpu2d::Texture* mask) {
    const gpu2d::ui::Theme& theme = painter.theme;
    painter.canvas.fillRoundRect(box, painter.px(theme.shape.smallRadius),
                                 painter.fade(thinned(theme.colours.inkMuted, standInBox)));
    if (mask == nullptr) {
        return;
    }
    const float side = box.width * standInShare;
    painter.canvas.image(mask->view(),
                         gpu2d::Rect{0.0f, 0.0f, static_cast<float>(mask->width()),
                                     static_cast<float>(mask->height())},
                         gpu2d::Rect{box.x + (box.width - side) * 0.5f,
                                     box.y + (box.height - side) * 0.5f, side, side},
                         painter.fade(thinned(theme.colours.inkMuted, standInIcon)));
}

void ImageView::paint(gpu2d::ui::Painter& painter) const {
    const gpu2d::ui::Theme& theme = painter.theme;
    const float radius = painter.px(theme.shape.smallRadius);
    if (const gpu2d::Texture* texture = images_.find(file_)) {
        const auto width = static_cast<float>(texture->width());
        const auto height = static_cast<float>(texture->height());
        const gpu2d::Rect shown = box(width, height);
        const Rect target{shown.x, shown.y, shown.width, shown.height};
        drawTextureRound(painter.canvas, RoundRect{target, radius}, texture->view(),
                         coverSource(width, height, target),
                         painter.fade(Colour{255, 255, 255, 255}));
        return;
    }
    if (bare_) {
        return;
    }
    const gpu2d::Rect placeholder = box(aspect_, 1.0f);
    painter.canvas.fillRoundRect(placeholder, radius, painter.fade(theme.colours.control));
    if (downloading_ && downloading_()) {
        drawCoverLoading(painter.canvas,
                         Rect{placeholder.x, placeholder.y, placeholder.width, placeholder.height},
                         painter.alpha, painter.now);
        return;
    }
    if (standIn_) {
        paintStandIn(painter, placeholder, standInMask(images_, *standIn_, placeholder.width));
    }
}

void ImageView::print(gpu2d::ui::PrintContext& context) const {
    const gpu2d::Texture* texture = images_.find(file_);
    context.out.add(std::string_view{file_.native()});
    context.out.add(texture);
    context.out.add(aspect_);
    context.out.add(whole_);
    context.out.add(standIn_);
    if (texture == nullptr && standIn_) {
        context.out.add(standInMask(images_, *standIn_, box(aspect_, 1.0f).width));
    }
    if (texture == nullptr && downloading_ && downloading_()) {
        context.out.add(context.now);
    }
    Widget::print(context);
}

void PictureBackdrop::print(gpu2d::ui::PrintContext& context) const {
    context.out.add(std::string_view{file_.native()});
    context.out.add(images_.find(file_));
    Backdrop::print(context);
}

void PictureBackdrop::paint(gpu2d::ui::Painter& painter) const {
    const gpu2d::Rect whole = painter.bled(frame_);
    gpu2d::ui::paintGround(painter.canvas, whole, gpu2d::ui::Ground::of(painter.theme.colours),
                           painter.alpha);
    if (const gpu2d::Texture* texture = images_.find(file_)) {
        const Rect target{whole.x, whole.y, whole.width, whole.height};
        painter.canvas.image(texture->view(),
                             coverSource(static_cast<float>(texture->width()),
                                         static_cast<float>(texture->height()), target),
                             whole, painter.fade(withAlpha(white, backdropOpacity)));
    }
    paintChildren(painter);
}

void WideBackdrop::print(gpu2d::ui::PrintContext& context) const {
    context.out.add(std::string_view{file_.native()});
    context.out.add(images_.find(file_));
    Backdrop::print(context);
}

void WideBackdrop::paint(gpu2d::ui::Painter& painter) const {
    const gpu2d::Rect whole = painter.bled(frame_);
    const auto ground = gpu2d::ui::Ground::of(painter.theme.colours);
    gpu2d::ui::paintGround(painter.canvas, whole, ground, painter.alpha);
    if (const gpu2d::Texture* texture = images_.find(file_)) {
        const gpu2d::Rect head{whole.x, whole.y, whole.width, std::round(whole.height * share)};
        const Rect target{head.x, head.y, head.width, head.height};
        painter.canvas.image(texture->view(),
                             coverSource(static_cast<float>(texture->width()),
                                         static_cast<float>(texture->height()), target),
                             head, painter.fade(white));
        const auto shade = [&](float across, float strength) {
            return painter.fade(thinned(ground.at(across, share), strength));
        };
        const gpu2d::Rect left{head.x, head.y, std::round(head.width * headerLeft), head.height};
        painter.canvas.fillRoundRect(
            left, 0.0f,
            gpu2d::Gradient::across(left, shade(0.0f, headerLeftShade), shade(headerLeft, 0.0f)));
        const float from = std::round(head.y + head.height * headerFadesAt);
        // A pixel past the picture, so no edge of it shows.
        const float to = head.bottom() + 1.0f;
        // The ground's colour changes across the screen, so each strip fades into its own.
        for (int i = 0; i < headerStrips; ++i) {
            const auto edge = [&](int at) {
                return std::round(head.x + head.width * static_cast<float>(at) /
                                               static_cast<float>(headerStrips));
            };
            const float across = (static_cast<float>(i) + 0.5f) / static_cast<float>(headerStrips);
            painter.canvas.fillRoundRect(
                gpu2d::Rect{edge(i), from, edge(i + 1) - edge(i), to - from}, 0.0f,
                gpu2d::Gradient{shade(across, 0.0f), shade(across, 1.0f), gpu2d::Point{0.0f, from},
                                gpu2d::Point{0.0f, to}});
        }
    }
    paintChildren(painter);
}

} // namespace opensu::ui
