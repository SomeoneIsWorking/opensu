// keyboard_chrome — the on-screen keyboard docked along the bottom edge as a chrome screen of the
// navigator: drawn with its fade, and while it is up its keys are parts the pointer focuses and
// presses, and the strip it covers takes every other press. While its settings are open their parts
// take the presses, and nothing under them is pressed.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "gpu2d/ui/screen.hpp"

#include "chrome_panel.hpp"
#include "on_screen_keyboard.hpp"
#include "on_screen_keyboard_painter.hpp"
#include "panel_fade.hpp"

namespace opensu::ui {

class KeyboardChrome final : public gpu2d::ui::Screen {
  public:
    KeyboardChrome(OnScreenKeyboard& keyboard, const input::Prompts& prompts, InterfaceText& text)
        : Screen{"keyboard", "Keyboard"}, keyboard_{keyboard}, painter_{prompts, text} {
    }

    /// What a press on a key does once it has the focus: the app's A; set once.
    void onPress(std::function<void()> pressed) {
        pressed_ = std::move(pressed);
    }
    /// What a press on a part of its settings, or on their button, does; set once.
    void onSettings(std::function<void(KeyboardSettingsPart)> pressed) {
        settled_ = std::move(pressed);
    }
    /// Draws in the interface theme's `palette`.
    void setPalette(const theme::Palette& palette) noexcept {
        painter_.setPalette(palette);
    }
    /// Before the navigator lays it out; follows the keyboard opening and closing. It stands clear
    /// of the `below` pixels at the bottom that the screen may hide.
    void setFrame(const ChromeFrame& frame, float below) noexcept;
    /// Where the window's room above the keyboard ends, in pixels: its top while it is up, else
    /// the window's bottom.
    [[nodiscard]] float top() const;

    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] std::optional<std::uint64_t> revision() const override;

  private:
    /// The window without what the screen may hide at its bottom.
    [[nodiscard]] Rect room() const noexcept;
    [[nodiscard]] KeyboardLayout layout() const;
    /// What takes the presses on `part` of the settings.
    [[nodiscard]] std::unique_ptr<ChromePart> settingsPart(std::string id,
                                                           KeyboardSettingsPart part);

    OnScreenKeyboard& keyboard_;
    OnScreenKeyboardPainter painter_;
    PanelFade fade_{FadeSpec{150.0f, 150.0f, 1.0f, 0.0f, 1.0f}};
    std::function<void()> pressed_;
    std::function<void(KeyboardSettingsPart)> settled_;
    ChromeFrame frame_;
    float below_{};
};

} // namespace opensu::ui
