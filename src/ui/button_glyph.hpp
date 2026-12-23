// button_glyph — iiSU's controller button glyphs (res/drawable*/input_glyph_*).
//
// iiSU draws each as a white image tinted with one colour: a ring with the button's letter or
// sign inside. The images cannot ship, so this draws the same shapes: + and - from their
// 24-unit vectors (drawable-anydpi), the letters at the PNGs' measured proportions. The shoulder
// buttons' (`lb_button.png`, `rb_button.png`) are a rounded outline with one large corner and the
// button's two letters; LT and RT take the same shape. iiSU has no d-pad, stick-click or Guide
// glyph: openSU draws a direction as the ring around an arrowhead, Search as a magnifier and
// the rest as a cap with the button's name.
#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "paint.hpp"

#include "gpu2d/ui/typesetter.hpp"

#include "input/prompts.hpp"

namespace opensu::ui {

/// With the keyboard and mouse last used, a glyph draws as the key bound to its button: a rounded
/// outline in the ring's size and stroke around the key's label. A pad-only painter always draws
/// the controller's glyph with its letter, for a page about the pad's buttons. With face positions
/// chosen, A, B, X and Y draw as the four buttons with the one meant filled.
class ButtonGlyphPainter {
  public:
    ButtonGlyphPainter(const input::Prompts& prompts, gpu2d::ui::Typesetter& text,
                       bool padOnly = false) noexcept
        : prompts_{&prompts}, text_{text}, padOnly_{padOnly} {
    }

    /// How wide the glyph for `key` is in a `box`-sized square: `box` for a controller button, and
    /// at least that for a key whose label is long.
    [[nodiscard]] float advance(std::string_view key, float box) const;

    /// Draws the glyph for `key` (`input::glyphOf`: "A", "+", "LB", "LT", "UP", "L3", "GUIDE") in a
    /// `box`-sized square centred on `centre`.
    void paint(Canvas& canvas, std::string_view key, Point centre, float box, Colour ink) const;
    /// Whether glyphs draw as keyboard keys: the keyboard and mouse were last used, and the painter
    /// is not pad-only.
    [[nodiscard]] bool keys() const noexcept;
    /// Whether A and B draw as a TV remote's OK and Back: one was last used, and the painter is not
    /// pad-only.
    [[nodiscard]] bool remote() const noexcept;
    /// Whether A, B, X and Y draw as where they sit.
    [[nodiscard]] bool positions() const noexcept;
    /// Adds the device whose glyphs it draws.
    void print(gpu2d::Fingerprint& out) const;
    /// The key cap text to draw for `key`, or nothing to draw the controller's glyph.
    [[nodiscard]] std::optional<std::string> capLabel(std::string_view key) const;

  private:
    /// The glyph shown for `key` on the device last used.
    [[nodiscard]] std::string_view shown(std::string_view key) const noexcept;

    const input::Prompts* prompts_;
    gpu2d::ui::Typesetter& text_;
    bool padOnly_;
};

} // namespace opensu::ui
