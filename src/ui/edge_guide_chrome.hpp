// edge_guide_chrome — the button a swipe in from the left edge shows (`input::EdgeSwipe`), which
// opens the Guide menu as the Guide button does: a way in on a touch screen whose pad's Guide stops
// answering. Over a game the shell types into, a second one under it opens the keyboard. A chrome
// screen of the navigator, drawn in the shell and over a running game for `edgeGuideShown` after
// the swipe.
#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>

#include "gpu2d/ui/screen.hpp"

#include "chrome_panel.hpp"
#include "input/edge_swipe.hpp"
#include "paint.hpp"
#include "touch_button.hpp"

namespace opensu::ui {

/// How long the button stays after the swipe that showed it.
inline constexpr std::chrono::milliseconds edgeGuideShown{3000};

class EdgeGuideChrome final : public gpu2d::ui::Screen {
  public:
    EdgeGuideChrome() : Screen{"edge-guide", "Guide"} {
    }

    /// What a tap on the button does: the app's Guide; set once.
    void onPress(std::function<void()> pressed) {
        pressed_ = std::move(pressed);
    }
    /// What a tap on the keyboard's button does; set once.
    void onKeyboard(std::function<void()> pressed) {
        keyboardPressed_ = std::move(pressed);
    }
    /// Whether the keyboard's button shows with the menu's.
    void offerKeyboard(bool offered) noexcept {
        keyboard_ = offered;
    }
    /// Before the navigator lays it out: the window, pixels per finger dp and the left safe inset.
    void setFrame(const ChromeFrame& frame, float fingerDp, float safeLeft) noexcept;
    /// Shows the button from this frame when one of the window's `fingers` swiped in from the left
    /// edge.
    void follow(std::span<const touch::Finger> fingers);
    [[nodiscard]] bool visible() const noexcept;
    /// Pixels from the left edge in which a touch is the shell's, over a game too: where a swipe
    /// starts, and the button while it shows.
    [[nodiscard]] float band() const noexcept;

    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] std::optional<std::uint64_t> revision() const override;

  private:
    /// The menu's button, in the middle of the edge, and the keyboard's under it.
    [[nodiscard]] Rect body(TouchButton button) const noexcept;
    [[nodiscard]] std::unique_ptr<ChromePart> part(const char* id,
                                                   const std::function<void()>& pressed);

    input::EdgeSwipe swipe_;
    TouchButtonPainter painter_;
    std::function<void()> pressed_;
    std::function<void()> keyboardPressed_;
    bool keyboard_{false};
    ChromeFrame frame_;
    float fingerDp_{1.0F};
    float safeLeft_{0.0F};
    std::optional<std::chrono::steady_clock::time_point> until_;
};

} // namespace opensu::ui
