#include "touch_keyboard_painter.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "keyboard_letters.hpp"

namespace opensu::ui {
namespace {

constexpr float letterSp = 19.0F;
constexpr float wordSp = 12.5F;
constexpr float aboveSp = 26.0F;
constexpr float cornerDp = 7.0F;
constexpr float edgeDp = 1.25F;
constexpr float strokeDp = 2.0F;
constexpr float haloDp = 1.25F;
constexpr float iconDp = 7.0F;
constexpr float aboveDp = 48.0F;
constexpr float aboveGapDp = 10.0F;
/// The tint a keyboard that is not see-through at all has.
constexpr float solidTint = 0.94F;

std::string_view capital(const TouchKeyboard& keyboard, const TouchKeyPlace& place) {
    return keyboard.shift() == TouchKeyboard::Shift::Off ? place.plain : place.capital;
}

/// The words on a key that has no letter or picture of its own; empty for one that has.
std::string_view wordsOn(const TouchKeyboard& keyboard, TouchKey key) {
    switch (key) {
    case TouchKey::Escape:
        return "Esc";
    case TouchKey::Tab:
        return "Tab";
    case TouchKey::Enter:
        return "Enter";
    case TouchKey::Page:
        return keyboard.page() == TouchKeyboard::Page::Letters ? "123 #&" : "abc";
    case TouchKey::Language:
    case TouchKey::Space:
        return key == TouchKey::Space ? input::label(keyboard.language())
                                      : input::shortLabel(keyboard.language());
    case TouchKey::System:
        return "Other";
    case TouchKey::HideTyping:
        return keyboard.hidesTyping() ? "Show typing" : "Hide typing";
    case TouchKey::Smaller:
        return "Smaller";
    case TouchKey::Larger:
        return "Larger";
    case TouchKey::Clearer:
        return "Clearer";
    case TouchKey::Fainter:
        return "Fainter";
    default:
        return {};
    }
}

} // namespace

void TouchKeyboardPainter::words(Canvas& canvas, std::string_view words, Point centre, float size,
                                 const Look& look) const {
    const Point corner{centre.x - (text_.measure(words, size) * 0.5F),
                       centre.y - (text_.lineHeight(size) * 0.5F)};
    text_.drawOutline(canvas, words, corner, size, haloDp * look.dp, look.halo);
    text_.draw(canvas, words, corner, size, look.ink);
}

void TouchKeyboardPainter::strokes(Canvas& canvas, std::initializer_list<Line> lines,
                                   const Look& look) const {
    // Every dark edge first, so none lies over another line.
    for (const Line& line : lines) {
        canvas.line(line.from, line.to, (strokeDp + (2.0F * haloDp)) * look.dp, look.halo);
    }
    for (const Line& line : lines) {
        canvas.line(line.from, line.to, strokeDp * look.dp, look.ink);
    }
}

void TouchKeyboardPainter::paintKey(Canvas& canvas, const TouchKeyboard& keyboard,
                                    const TouchKeyPlace& place, bool lit, const Look& look) const {
    const float radius = cornerDp * look.dp;
    const bool on = place.key == TouchKey::Shift && keyboard.shift() != TouchKeyboard::Shift::Off;
    canvas.fillRoundRect(onCanvas(place.at), radius, lit || on ? look.filled : look.tint);
    canvas.strokeRoundRect(onCanvas(place.at), radius, edgeDp * look.dp, look.edge);
    const Point centre{place.at.centreX(), place.at.centreY()};
    const float icon = iconDp * look.dp;
    const auto arrow = [&](float x, float y) {
        const Point tip{centre.x + (x * icon), centre.y + (y * icon)};
        const Point tail{centre.x - (x * icon), centre.y - (y * icon)};
        // The head's two sides, turned back from the tip.
        const float back = icon * 0.8F;
        strokes(canvas,
                {{tail, tip},
                 {tip, Point{tip.x - ((x + y) * back), tip.y - ((y + x) * back)}},
                 {tip, Point{tip.x - ((x - y) * back), tip.y - ((y - x) * back)}}},
                look);
    };
    switch (place.key) {
    case TouchKey::Character:
        words(canvas, capital(keyboard, place), centre, letterSp * look.dp, look);
        return;
    case TouchKey::Left:
        arrow(-1.0F, 0.0F);
        return;
    case TouchKey::Right:
        arrow(1.0F, 0.0F);
        return;
    case TouchKey::Up:
        arrow(0.0F, -1.0F);
        return;
    case TouchKey::Down:
        arrow(0.0F, 1.0F);
        return;
    case TouchKey::Shift:
        words(canvas, keyboard.shift() == TouchKeyboard::Shift::Locked ? "SHIFT" : "Shift", centre,
              wordSp * look.dp, look);
        return;
    case TouchKey::Backspace: {
        // The key every keyboard has: a box with a tip to the left and a cross in it.
        const float tall = icon * 1.1F;
        const Point tip{centre.x - (icon * 1.9F), centre.y};
        const float in = centre.x - (icon * 0.8F);
        const float out = centre.x + (icon * 1.6F);
        const Point middle{(in + out) * 0.5F, centre.y};
        const float cross = icon * 0.5F;
        const float top = centre.y - tall;
        const float bottom = centre.y + tall;
        strokes(
            canvas,
            {{tip, Point{in, top}},
             {tip, Point{in, bottom}},
             {Point{in, top}, Point{out, top}},
             {Point{in, bottom}, Point{out, bottom}},
             {Point{out, top}, Point{out, bottom}},
             {Point{middle.x - cross, middle.y - cross}, Point{middle.x + cross, middle.y + cross}},
             {Point{middle.x - cross, middle.y + cross},
              Point{middle.x + cross, middle.y - cross}}},
            look);
        return;
    }
    case TouchKey::Close: {
        const float reach = icon * 0.8F;
        strokes(
            canvas,
            {{Point{centre.x - reach, centre.y - reach}, Point{centre.x + reach, centre.y + reach}},
             {Point{centre.x - reach, centre.y + reach},
              Point{centre.x + reach, centre.y - reach}}},
            look);
        return;
    }
    case TouchKey::Settings:
        // Two sliders.
        for (const float side : {-1.0F, 1.0F}) {
            const float y = centre.y + (side * icon * 0.6F);
            strokes(canvas,
                    {{Point{centre.x - (icon * 1.2F), y}, Point{centre.x + (icon * 1.2F), y}}},
                    look);
            const Point knob{centre.x + (side * icon * 0.5F), y};
            canvas.fillCircle(knob, icon * 0.55F, look.halo);
            canvas.fillCircle(knob, icon * 0.4F, look.ink);
        }
        return;
    case TouchKey::Handle: {
        const float across = icon * 2.0F;
        const float apart = icon * 0.4F;
        strokes(canvas,
                {{Point{centre.x - across, centre.y - apart},
                  Point{centre.x + across, centre.y - apart}},
                 {Point{centre.x - across, centre.y + apart},
                  Point{centre.x + across, centre.y + apart}}},
                look);
        return;
    }
    default:
        words(canvas, wordsOn(keyboard, place.key), centre, wordSp * look.dp, look);
        return;
    }
}

void TouchKeyboardPainter::paintLine(Canvas& canvas, const TouchKeyboard& keyboard, const Rect& at,
                                     const Look& look) const {
    canvas.fillRoundRect(onCanvas(at), cornerDp * look.dp, look.tint);
    const float size = wordSp * look.dp;
    const float pad = cornerDp * look.dp;
    std::string shown = keyboard.typed();
    if (shown.empty()) {
        shown = "What you type shows here";
    } else if (keyboard.hidesTyping()) {
        shown = "Typing is hidden";
    }
    // The end of the line, where the game's caret is, is what stays in view.
    const float room = at.width - (2.0F * pad);
    while (shown.size() > 1 && text_.measure(shown, size) > room) {
        shown = std::string{withoutFirst(shown)};
    }
    const float half = text_.measure(shown, size) * 0.5F;
    words(canvas, shown, Point{at.x + pad + half, at.centreY()}, size, look);
}

void TouchKeyboardPainter::paintAbove(Canvas& canvas, const TouchKeyboard& keyboard,
                                      const TouchKeyPlace& place, const Look& look) const {
    const float side = aboveDp * look.dp;
    const Rect box{place.at.centreX() - (side * 0.5F),
                   std::max(0.0F, place.at.y - (aboveGapDp * look.dp) - side), side, side};
    canvas.fillRoundRect(onCanvas(box), cornerDp * look.dp, look.filled);
    canvas.strokeRoundRect(onCanvas(box), cornerDp * look.dp, edgeDp * look.dp, look.edge);
    words(canvas, capital(keyboard, place), Point{box.centreX(), box.centreY()}, aboveSp * look.dp,
          look);
}

void TouchKeyboardPainter::paint(Canvas& canvas, const TouchKeyboard& keyboard,
                                 TouchKeyboard::Clock::time_point now, float alpha) const {
    const TouchKeyboardLayout layout = keyboard.layout();
    const float through = static_cast<float>(keyboard.choice().seeThrough) / 100.0F;
    const auto shade = [alpha](Colour colour, float strength) {
        colour.a = static_cast<std::uint8_t>(std::lround(255.0F * strength * alpha));
        return colour;
    };
    constexpr Colour white{255, 255, 255, 255};
    constexpr Colour night{12, 14, 20, 255};
    const Look look{.dp = layout.unit,
                    .alpha = alpha,
                    .tint = shade(night, solidTint * (1.0F - through)),
                    .edge = shade(white, 0.55F),
                    .ink = shade(white, 1.0F),
                    .halo = shade(night, 0.75F),
                    .filled = shade(Colour{38, 132, 255, 255}, 0.9F)};
    for (const TouchKeyPlace& place : layout.keys) {
        if (place.key == TouchKey::Line) {
            paintLine(canvas, keyboard, place.at, look);
        } else {
            paintKey(canvas, keyboard, place, keyboard.lit(place, now), look);
        }
    }
    for (const TouchKeyPlace& place : layout.keys) {
        if (place.key == TouchKey::Character && keyboard.held(place)) {
            paintAbove(canvas, keyboard, place, look);
        }
    }
}

} // namespace opensu::ui
