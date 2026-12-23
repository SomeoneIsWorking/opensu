#include "person_card.hpp"

#include <cmath>

#include "gpu2d/ui/text_fit.hpp"

#include "round_shape.hpp"
#include "tile_painter.hpp"

namespace opensu::ui {
namespace {

namespace tk = gpu2d::ui;

/// The picture's side, and the room round it and before the words, in dp.
constexpr float pictureDp = 56.0f;
constexpr float ringDp = 3.0f;
constexpr float dotDp = 14.0f;
/// The stand-in icon's share of the picture.
constexpr float standInShare = 0.5f;
/// How much of the faint ink its ground takes.
constexpr float standInGround = 0.12f;
constexpr Colour playingGreen{0x2E, 0x9A, 0x4E, 255};
constexpr Colour onlineBlue{0x2F, 0x86, 0xD6, 255};
constexpr Colour awayAmber{0xE0, 0xA0, 0x3C, 255};

float insetDp(const tk::Theme& theme) noexcept {
    return theme.spacing.gap * 2.0f;
}

gpu2d::Rect pictureBox(const tk::Theme& theme, const gpu2d::Rect& frame) noexcept {
    const float side = theme.px(pictureDp);
    return gpu2d::Rect{frame.x + theme.px(insetDp(theme)), frame.y + (frame.height - side) * 0.5f,
                       side, side};
}

} // namespace

gpu2d::Colour presenceColour(const tk::Theme& theme, Presence presence) noexcept {
    switch (presence) {
    case Presence::Playing:
        return playingGreen;
    case Presence::Online:
        return onlineBlue;
    case Presence::Away:
        return awayAmber;
    case Presence::Offline:
        break;
    }
    return theme.colours.inkFaint;
}

tk::Size PersonCard::measure(tk::LayoutContext& context, float maxWidth) {
    const tk::Theme& theme = context.theme;
    const float width = fixedWidth() ? theme.px(*fixedWidth()) : maxWidth;
    return tk::Size{width, theme.px(pictureDp + 2.0f * insetDp(theme))};
}

void PersonCard::arrange(tk::LayoutContext& context, const gpu2d::Rect& frame) {
    frame_ = frame;
    images_.want(picture_);
    const tk::Theme& theme = context.theme;
    const float inset = theme.px(insetDp(theme));
    const float room = frame.width - theme.px(pictureDp) - 3.0f * inset;
    const float badge =
        text_.badge.empty()
            ? 0.0f
            : context.text.measure(text_.badge, theme.px(theme.type.caption)) + inset;
    nameShown_ = tk::fitted(context.text, text_.name, room - badge, theme.px(theme.type.body));
    lineShown_ = tk::fitted(context.text, text_.line, room, theme.px(theme.type.caption));
}

float PersonCard::cornerRadius(const tk::Theme& theme) const {
    return theme.px(theme.shape.radius);
}

bool PersonCard::act(tk::Action action, tk::ActContext& context) {
    if (action != tk::Action::Accept || !pressed_) {
        return false;
    }
    context.sound(tk::Sound::Activate);
    pressed_();
    return true;
}

std::vector<tk::Hint> PersonCard::hints() const {
    return {tk::Hint{{tk::Action::Accept}, "Open"}};
}

void PersonCard::paint(tk::Painter& painter) const {
    const tk::Theme& theme = painter.theme;
    painter.canvas.fillRoundRect(frame_, cornerRadius(theme),
                                 painter.fade(painter.focused == id() ? theme.colours.controlFocused
                                                                      : theme.colours.control));
    const gpu2d::Rect box = pictureBox(theme, frame_);
    const float radius = painter.px(theme.shape.smallRadius);
    const Colour colour = presenceColour(theme, presence_);
    const float dim = presence_ == Presence::Offline ? 0.55f : 1.0f;
    const auto dimmed = [dim](Colour ink) {
        ink.a = static_cast<std::uint8_t>(std::lround(static_cast<float>(ink.a) * dim));
        return ink;
    };
    if (const gpu2d::Texture* texture = images_.find(picture_)) {
        const Rect target{box.x, box.y, box.width, box.height};
        drawTextureRound(painter.canvas, RoundRect{target, radius}, texture->view(),
                         coverSource(static_cast<float>(texture->width()),
                                     static_cast<float>(texture->height()), target),
                         painter.fade(dimmed(Colour{255, 255, 255, 255})));
    } else {
        painter.canvas.fillRoundRect(
            box, radius,
            painter.fade(tk::mix(theme.colours.control, theme.colours.inkMuted, standInGround)));
        const int pixels = static_cast<int>(std::lround(box.width * standInShare));
        if (const gpu2d::Texture* mask = images_.icon(Icon::Person, pixels)) {
            const auto side = static_cast<float>(pixels);
            painter.canvas.image(mask->view(),
                                 gpu2d::Rect{0.0f, 0.0f, static_cast<float>(mask->width()),
                                             static_cast<float>(mask->height())},
                                 gpu2d::Rect{box.x + (box.width - side) * 0.5f,
                                             box.y + (box.height - side) * 0.5f, side, side},
                                 painter.fade(theme.colours.inkFaint));
        }
    }
    if (presence_ != Presence::Offline) {
        const float dot = painter.px(dotDp);
        const gpu2d::Point corner{box.x + box.width - dot * 0.25f,
                                  box.y + box.height - dot * 0.25f};
        painter.canvas.fillCircle(corner, dot * 0.5f + painter.px(ringDp),
                                  painter.fade(painter.focused == id()
                                                   ? theme.colours.controlFocused
                                                   : theme.colours.control));
        painter.canvas.fillCircle(corner, dot * 0.5f, painter.fade(colour));
    }
    const float inset = painter.px(insetDp(theme));
    const float name = painter.text.lineHeight(painter.px(theme.type.body));
    const float line = painter.text.lineHeight(painter.px(theme.type.caption));
    const float gap = painter.px(4.0f);
    const float top = frame_.y + (frame_.height - name - gap - line) * 0.5f;
    const float left = box.x + box.width + inset;
    painter.label(nameShown_, gpu2d::Point{left, top + name * 0.5f}, theme.type.body,
                  presence_ == Presence::Offline ? theme.colours.inkMuted : theme.colours.ink);
    painter.label(lineShown_, gpu2d::Point{left, top + name + gap + line * 0.5f},
                  theme.type.caption,
                  presence_ == Presence::Playing ? colour : theme.colours.inkMuted);
    if (!text_.badge.empty()) {
        const float width = painter.text.measure(text_.badge, painter.px(theme.type.caption));
        painter.label(text_.badge,
                      gpu2d::Point{frame_.x + frame_.width - inset - width, top + name * 0.5f},
                      theme.type.caption, theme.accentInk());
    }
}

void PersonCard::print(tk::PrintContext& context) const {
    context.out.add(std::string_view{picture_.native()});
    context.out.add(images_.find(picture_));
    context.out.add(images_.icon(Icon::Person, 1) != nullptr);
    context.out.add(static_cast<int>(presence_));
    context.out.add(std::string_view{nameShown_});
    context.out.add(std::string_view{lineShown_});
    context.out.add(std::string_view{text_.badge});
    Widget::print(context);
}

} // namespace opensu::ui
