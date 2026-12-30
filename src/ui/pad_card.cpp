#include "pad_card.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>

#include "gpu2d/ui/text_fit.hpp"

#include "battery_painter.hpp"
#include "pad_look.hpp"

namespace opensu::ui {
namespace {

namespace tk = gpu2d::ui;

/// In dp.
constexpr float inset = 18.0f;
constexpr float badgeHeight = 32.0f;
constexpr float badgePad = 13.0f;
constexpr float pictureWidth = 230.0f;
constexpr float gap = 8.0f;
constexpr float batterySide = 26.0f;
constexpr gpu2d::Colour darkInk{0x16, 0x10, 0x2A, 255};
constexpr gpu2d::Colour lightInk{255, 255, 255, 255};

gpu2d::Colour inkOn(const gpu2d::Colour& fill) noexcept {
    const int light = 299 * fill.r + 587 * fill.g + 114 * fill.b;
    return light > 140 * 1000 ? darkInk : lightInk;
}

void centred(tk::Painter& painter, const std::string& words, const gpu2d::Rect& card, float middle,
             float size, gpu2d::Colour colour) {
    const float width = painter.text.measure(words, painter.px(size));
    painter.label(words, gpu2d::Point{card.x + (card.width - width) * 0.5f, middle}, size, colour);
}

} // namespace

tk::Size PadCard::measure(tk::LayoutContext& context, float maxWidth) {
    const tk::Theme& theme = context.theme;
    const float width = fixedWidth() ? theme.px(*fixedWidth()) : maxWidth;
    const float picture =
        std::min(theme.px(pictureWidth), width - 2.0f * theme.px(inset)) / padDrawingWidth;
    const float lines = context.text.lineHeight(theme.px(theme.type.body)) +
                        context.text.lineHeight(theme.px(theme.type.caption)) +
                        context.text.lineHeight(theme.px(theme.type.value));
    return tk::Size{width, 2.0f * theme.px(inset) + theme.px(badgeHeight) +
                               picture * padDrawingHeight + 3.0f * theme.px(gap) + lines};
}

void PadCard::arrange(tk::LayoutContext& context, const gpu2d::Rect& frame) {
    frame_ = frame;
    const tk::Theme& theme = context.theme;
    const float room = frame.width - 2.0f * theme.px(inset);
    const float width = std::min(theme.px(pictureWidth), room);
    picture_ = gpu2d::Rect{frame.x + (frame.width - width) * 0.5f,
                           frame.y + theme.px(inset) + theme.px(badgeHeight), width,
                           width * padDrawingHeight / padDrawingWidth};
    static_cast<void>(drawing(picture_));
    nameShown_ = tk::fitted(context.text, name_, room, theme.px(theme.type.body));
    linkShown_ = tk::fitted(context.text, link_, room, theme.px(theme.type.caption));
    heldShown_ = pad_.held.empty() ? std::string{}
                                   : tk::fitted(context.text, pad_.held + " pressed", room,
                                                theme.px(theme.type.value));
}

const gpu2d::Texture* PadCard::drawing(const gpu2d::Rect& box) const {
    return images_.picture(padDrawing(pad_.make), static_cast<int>(std::lround(box.width)),
                           static_cast<int>(std::lround(box.height)),
                           padSwaps(padColour(pad_.colour)));
}

float PadCard::cornerRadius(const tk::Theme& theme) const {
    return theme.px(theme.shape.radius);
}

bool PadCard::act(tk::Action action, tk::ActContext& context) {
    const std::function<void()>* wanted = action == tk::Action::Accept      ? &actions_.pressed
                                          : action == tk::Action::Secondary ? &actions_.secondary
                                                                            : nullptr;
    if (wanted == nullptr || !*wanted) {
        return false;
    }
    context.sound(tk::Sound::Activate);
    (*wanted)();
    return true;
}

std::vector<tk::Hint> PadCard::hints() const {
    std::vector<tk::Hint> hints;
    if (actions_.pressed) {
        hints.push_back(tk::Hint{{tk::Action::Accept}, "Open"});
    }
    if (actions_.secondary) {
        hints.push_back(tk::Hint{{tk::Action::Secondary}, actions_.secondaryName});
    }
    return hints;
}

void PadCard::paint(tk::Painter& painter) const {
    const tk::Theme& theme = painter.theme;
    const gpu2d::Colour badge = padBadge(padColour(pad_.colour), pad_.player);
    const bool lit = !pad_.held.empty();
    const float radius = cornerRadius(theme);
    const gpu2d::Colour fill =
        lit || painter.focused == id() ? theme.colours.controlFocused : theme.colours.control;
    painter.canvas.fillRoundRect(frame_, radius, painter.fade(fill));
    if (lit) {
        painter.canvas.strokeRoundRect(frame_, radius, painter.px(theme.shape.focusRing),
                                       painter.fade(badge));
    }

    const std::string player = "Player " + std::to_string(pad_.player);
    const float words = painter.text.measure(player, painter.px(theme.type.caption));
    const gpu2d::Rect pill{frame_.x + painter.px(inset), frame_.y + painter.px(inset),
                           words + 2.0f * painter.px(badgePad), painter.px(badgeHeight)};
    const float line = pill.y + pill.height * 0.5f;
    painter.canvas.fillRoundRect(pill, painter.px(theme.shape.smallRadius), painter.fade(badge));
    painter.label(player, gpu2d::Point{pill.x + painter.px(badgePad), line}, theme.type.caption,
                  inkOn(badge));
    if (pad_.battery) {
        const float right = frame_.x + frame_.width - painter.px(inset);
        const float left = painter.labelEndingAt(std::to_string(pad_.battery->percent) + "%",
                                                 gpu2d::Point{right, line}, theme.type.caption,
                                                 theme.colours.inkMuted);
        drawBattery(painter.canvas, left - painter.px(batterySide + gap), line,
                    painter.px(batterySide), *pad_.battery, painter.fade(theme.colours.ink));
    }

    if (const gpu2d::Texture* texture = drawing(picture_)) {
        painter.canvas.image(texture->view(),
                             gpu2d::Rect{0.0f, 0.0f, static_cast<float>(texture->width()),
                                         static_cast<float>(texture->height())},
                             picture_, painter.fade(lightInk));
    }

    float y = picture_.y + picture_.height + painter.px(gap);
    const auto next = [&painter, &y, this](const std::string& text, float size,
                                           gpu2d::Colour colour) {
        const float height = painter.text.lineHeight(painter.px(size));
        centred(painter, text, frame_, y + height * 0.5f, size, colour);
        y += height + painter.px(gap * 0.5f);
    };
    next(nameShown_, theme.type.body, theme.colours.ink);
    next(linkShown_, theme.type.caption, theme.colours.inkMuted);
    next(heldShown_, theme.type.value, theme.colours.ink);
}

void PadCard::print(gpu2d::ui::PrintContext& context) const {
    context.out.add(drawing(picture_));
    context.out.add(std::string_view{pad_.colour});
    context.out.add(static_cast<int>(pad_.player));
    context.out.add(pad_.battery ? pad_.battery->percent : -1);
    context.out.add(pad_.battery && pad_.battery->charging);
    context.out.add(std::string_view{nameShown_});
    context.out.add(std::string_view{linkShown_});
    context.out.add(std::string_view{heldShown_});
    Widget::print(context);
}

} // namespace opensu::ui
