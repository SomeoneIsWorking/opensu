// screen_stack — the shell's one stack of interface-toolkit screens (Home at the bottom, Settings
// and what opens over them), with the face, glyphs and theme they are drawn with and the pictures
// they show. The shell lays it out each tick over the whole window and draws it under the top bar;
// the app pushes screens and hands it input.
#pragma once

#include <chrono>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/navigator.hpp"
#include "interface_theme.hpp"

#include "button_glyph.hpp"
#include "interface_prompts.hpp"
#include "interface_text.hpp"
#include "paint.hpp"
#include "screen_images.hpp"

namespace opensu::ui {

/// What the shell's chrome takes from the window, which a full screen leaves room for.
struct Chrome {
    /// The top bar's height below the safe area's top, in pixels.
    float top{};
    /// The safe area's width, in pixels.
    float width{};
    /// The safe area's height, in pixels.
    float height{};

    void print(gpu2d::Fingerprint& out) const {
        out.add(top);
        out.add(width);
        out.add(height);
    }
};

class ScreenStack {
  public:
    using Clock = std::chrono::steady_clock;

    /// The screens' pictures come through `images`, their icons from `icons` and the
    /// consoles' glyphs from `consoles`.
    ScreenStack(const input::Prompts& prompts, InterfaceText& text,
                const OnScreenKeyboard& keyboard, gpu2d::ImageLoader& images, IconAtlas& icons,
                ConsoleArt& consoles)
        : glyphs_{prompts, text}, prompts_{glyphs_, keyboard}, navigator_{text, prompts_, {}},
          images_{images, icons, &consoles} {
    }

    [[nodiscard]] gpu2d::ui::Navigator& navigator() noexcept {
        return navigator_;
    }
    [[nodiscard]] const gpu2d::ui::Navigator& navigator() const noexcept {
        return navigator_;
    }
    [[nodiscard]] const Chrome& chrome() const noexcept {
        return chrome_;
    }
    [[nodiscard]] ScreenImages& images() noexcept {
        return images_;
    }
    /// Sets the clock and `tokens`' theme and lays the screens out over `window` inside `safe`,
    /// under `chrome`, the overlays above the `covered` strip a docked keyboard takes; drops the
    /// pictures once nothing is drawn; with `touch` the screens show their touch controls.
    void layout(Clock::time_point now, const gpu2d::Rect& window, float covered, Density density,
                const theme::InterfaceTheme& tokens, Chrome chrome, bool touch,
                const gpu2d::ui::Insets& safe);
    /// The screens that fill the window, drawn under the shell's chrome.
    void paintPages(Canvas& canvas);
    /// The overlays over them (the Guide menu, dialogs, lists), drawn over the chrome.
    void paintOverlays(Canvas& canvas);
    /// Adds what the screens and their chrome draw as last laid out at `now`, the clock while
    /// a picture is still loading.
    void print(gpu2d::Fingerprint& out, Clock::time_point now) const;

  private:
    ButtonGlyphPainter glyphs_;
    InterfacePrompts prompts_;
    gpu2d::ui::Navigator navigator_;
    Chrome chrome_;
    ScreenImages images_;
};

} // namespace opensu::ui
