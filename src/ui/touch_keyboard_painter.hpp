// touch_keyboard_painter — draws the touch keyboard over a running game: thin outlines and
// letters with a dark edge on a tint as strong as the player chose, so both a white and a black
// picture behind it leave the letters readable. A pressed key fills in and shows its letter above
// the finger.
#pragma once

#include <initializer_list>
#include <string_view>

#include "interface_text.hpp"
#include "paint.hpp"
#include "touch_keyboard.hpp"

namespace opensu::ui {

class TouchKeyboardPainter {
  public:
    explicit TouchKeyboardPainter(InterfaceText& text) noexcept : text_{text} {
    }

    /// Draws `keyboard` where its layout puts it, at opacity `alpha`.
    void paint(Canvas& canvas, const TouchKeyboard& keyboard, TouchKeyboard::Clock::time_point now,
               float alpha) const;

  private:
    /// How it is drawn this frame.
    struct Look {
        float dp{};
        float alpha{};
        Colour tint;
        Colour edge;
        Colour ink;
        Colour halo;
        Colour filled;
    };

    struct Line {
        Point from;
        Point to;
    };

    void paintKey(Canvas& canvas, const TouchKeyboard& keyboard, const TouchKeyPlace& place,
                  bool lit, const Look& look) const;
    /// What was typed, its end in view, or what stands for it.
    void paintLine(Canvas& canvas, const TouchKeyboard& keyboard, const Rect& at,
                   const Look& look) const;
    /// The letter of a key a finger covers, above it.
    void paintAbove(Canvas& canvas, const TouchKeyboard& keyboard, const TouchKeyPlace& place,
                    const Look& look) const;
    /// `words` centred on `centre` in a colour that shows on any picture.
    void words(Canvas& canvas, std::string_view words, Point centre, float size,
               const Look& look) const;
    /// The lines of one icon, dark edges behind them.
    void strokes(Canvas& canvas, std::initializer_list<Line> lines, const Look& look) const;

    InterfaceText& text_;
};

} // namespace opensu::ui
