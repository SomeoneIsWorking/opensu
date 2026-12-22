// on_screen_keyboard_painter — draws the on-screen keyboard docked along the bottom edge on a
// translucent card: the daisy wheel's ring of petals with their characters in miniature, the
// picked petal's characters large in the A/B/X/Y diamond and between them the set strip and the
// hints; or the regular grid's keys beside the hints. The field it types into is drawn above it by
// the screen that holds the field; over a game a preview line above the strip echoes what it typed.
// Its settings, while open, are a card on top of the dock.
// Its colours are an interface theme's palette.
#pragma once

#include <string_view>
#include <vector>

#include "button_glyph.hpp"
#include "hint_row.hpp"
#include "interface_text.hpp"
#include "on_screen_keyboard.hpp"
#include "panel_fade.hpp"
#include "theme/interface_theme.hpp"

namespace opensu::ui {

class OnScreenKeyboardPainter {
  public:
    OnScreenKeyboardPainter(const input::Prompts& prompts, InterfaceText& text) noexcept
        : prompts_{&prompts}, text_{text}, glyphs_{prompts, text} {
    }

    /// Draws `keyboard` docked in a `size` frame at `dp` pixels per dp, as faded and scaled by
    /// `look`.
    void paint(Canvas& canvas, const OnScreenKeyboard& keyboard, Point size, float dp,
               const PanelLook& look) const;

    /// Draws in `palette`'s colours from now on; the default palette's until set.
    void setPalette(const theme::Palette& palette) noexcept;

    /// The hints the keyboard shows for the device last used.
    [[nodiscard]] std::vector<HintPrompt> hints(const OnScreenKeyboard& keyboard) const;

  private:
    /// The palette's colours as the keyboard uses them.
    struct Inks {
        Colour dock;
        Colour card;
        Colour wheel;
        Colour accent;
        Colour onAccent;
        Colour ink;
        Colour inkSoft;
    };
    [[nodiscard]] static Inks inksOf(const theme::Palette& palette) noexcept;

    void paintGrid(Canvas& canvas, const OnScreenKeyboard& keyboard, const KeyboardLayout& layout,
                   float alpha) const;
    void paintWheel(Canvas& canvas, const OnScreenKeyboard& keyboard, const KeyboardLayout& layout,
                    float alpha) const;
    /// The sets between LT and RT and the shoulder buttons' actions, centred on `centre` at `unit`
    /// pixels per dp; returns their width. Only measures when `draw` is false.
    float paintStrip(Canvas& canvas, const OnScreenKeyboard& keyboard, Point centre, float unit,
                     float alpha, bool draw) const;
    /// What was typed into the game, its end in view, on a pill filling `line`.
    void paintPreview(Canvas& canvas, std::string_view typed, const Rect& line, float unit,
                      float alpha) const;
    /// The settings' button in the dock, or their Back: `key`'s glyph and `label` on a pill filling
    /// `pill`.
    void paintButton(Canvas& canvas, std::string_view key, std::string_view label, const Rect& pill,
                     bool chosen, float alpha) const;
    /// The settings' card on top of the dock.
    void paintSettings(Canvas& canvas, const OnScreenKeyboard& keyboard, const KeyboardLayout& dock,
                       float alpha) const;
    /// `hints` centred in `line`, shrunk from `unit` to fit its width.
    void paintHints(Canvas& canvas, std::span<const HintPrompt> hints, const Rect& line, float unit,
                    float alpha) const;

    const input::Prompts* prompts_;
    InterfaceText& text_;
    ButtonGlyphPainter glyphs_;
    Inks inks_{inksOf(theme::Palette{})};
};

} // namespace opensu::ui
