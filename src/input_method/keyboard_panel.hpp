// keyboard_panel — openSU's on-screen keyboard as the input method's panel: one SDL window on the
// input method's own Wayland connection, its surface the input panel (`InputMethodLink::dock`),
// as wide as the output it is on and a fifth of its height, drawn by the shell's painter. The
// pads (SDL's) press what `ui::pressButton` says and a tap presses the key under it; what they
// type goes to the focused field: characters committed, Delete as BackSpace, Done as Return and
// the caret as the arrows. The paste is the clipboard's text. It draws only when something it shows
// changed and its last frame was shown (`PanelFrames`), and sleeps on SDL's events between.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>

#include <SDL3/SDL_events.h>

#include "display/scale.hpp"
#include "gamepad/sdl_pads.hpp"
#include "gpu2d/canvas.hpp"
#include "gpu2d/gpu_window.hpp"
#include "input/keyboard_style.hpp"
#include "input/prompts.hpp"
#include "input_method_link.hpp"
#include "interface_text.hpp"
#include "keyboard_buttons.hpp"
#include "on_screen_keyboard.hpp"
#include "on_screen_keyboard_painter.hpp"
#include "panel_frames.hpp"

namespace opensu::input_method {

class KeyboardPanel {
  public:
    /// The panel on `link`'s connection in `style` and `palette`'s colours, its face from `assets`.
    KeyboardPanel(InputMethodLink& link, input::KeyboardStyle style, const theme::Palette& palette,
                  const std::filesystem::path& assets);

    /// Reads the pads and draws when owed until the compositor ends the program.
    void run();

  private:
    /// Fits the window to the output it is docked on: as wide, a fifth as tall.
    void fit();
    void hear(const gamepad::Event& event);
    /// The pointer pressed at `x`, `y` in the window's pixels.
    void tap(float x, float y);
    void apply(const ui::KeyPress& press);
    void paint();
    /// The docked output's size in pixels, which the keyboard lays out in, its bottom on the
    /// window's; none before the compositor has said it.
    [[nodiscard]] std::optional<gpu2d::Point> outputPixels() const;

    InputMethodLink& link_;
    gpu2d::GpuWindow window_;
    gpu2d::Canvas canvas_;
    ui::InterfaceText text_;
    input::Prompts prompts_;
    ui::OnScreenKeyboard keyboard_;
    ui::OnScreenKeyboardPainter painter_;
    gamepad::SdlPads pads_{true};
    display::DisplayScale scale_{{}};
    PanelFrames frames_;
    /// The SDL event the link pushes to wake the loop.
    std::uint32_t wakeEvent_{SDL_RegisterEvents(1)};
};

} // namespace opensu::input_method
