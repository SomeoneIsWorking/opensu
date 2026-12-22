// interface_prompts — the interface toolkit's prompts (`gpu2d::ui::Prompts`) drawn as the button
// glyphs of the device last used, or with the keyboard the key that does each action; none while
// the pad's on-screen keyboard is up, whose own row names its buttons.
#pragma once

#include <optional>
#include <string_view>

#include "button_glyph.hpp"
#include "on_screen_keyboard.hpp"

namespace opensu::ui {

/// The interface toolkit's prompts, drawn as the glyphs of the device last used.
class InterfacePrompts final : public gpu2d::ui::Prompts {
  public:
    InterfacePrompts(const ButtonGlyphPainter& glyphs, const OnScreenKeyboard& keyboard) noexcept
        : glyphs_{glyphs}, keyboard_{keyboard} {
    }

    [[nodiscard]] float width(gpu2d::ui::Action action, float height) override;
    void draw(gpu2d::Canvas& canvas, gpu2d::ui::Action action, const gpu2d::Rect& box,
              gpu2d::Colour ink) override;
    [[nodiscard]] bool bound(gpu2d::ui::Action action, bool typing) override;
    /// OK held, on a TV remote.
    [[nodiscard]] std::optional<gpu2d::ui::Hint> rest() const override;
    void print(gpu2d::Fingerprint& out) const override;

  private:
    /// The glyph `action` shows: its button, or with the keyboard the key that does it.
    [[nodiscard]] std::string_view glyph(gpu2d::ui::Action action) const;

    const ButtonGlyphPainter& glyphs_;
    const OnScreenKeyboard& keyboard_;
};

} // namespace opensu::ui
