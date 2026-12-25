#include "edge_guide_chrome.hpp"

#include "gpu2d/fingerprint.hpp"

#include "hud.hpp"

namespace opensu::ui {

namespace {

/// The room between the buttons and the edge, and between the two, in finger dp.
constexpr float edgeGapDp = 8.0F;
constexpr const char* buttonId = "edge-guide/menu";
constexpr const char* keyboardId = "edge-guide/keyboard";

} // namespace

void EdgeGuideChrome::setFrame(const ChromeFrame& frame, float fingerDp, float safeLeft) noexcept {
    frame_ = frame;
    fingerDp_ = fingerDp;
    safeLeft_ = safeLeft;
    if (until_ && frame.now >= *until_) {
        until_.reset();
    }
}

void EdgeGuideChrome::follow(std::span<const touch::Finger> fingers) {
    if (swipe_.feed(fingers, fingerDp_)) {
        until_ = frame_.now + edgeGuideShown;
    }
}

bool EdgeGuideChrome::visible() const noexcept {
    return until_.has_value();
}

Rect EdgeGuideChrome::body(TouchButton button) const noexcept {
    const float size = touchButtonDp * fingerDp_;
    const float gap = edgeGapDp * fingerDp_;
    const float below = button == TouchButton::Keyboard ? size + gap : 0.0F;
    return Rect{safeLeft_ + gap, ((frame_.height - size) * 0.5F) + below, size, size};
}

float EdgeGuideChrome::band() const noexcept {
    if (!visible()) {
        return input::edgeSwipeStartDp * fingerDp_;
    }
    const Rect button = body(TouchButton::Menu);
    return button.x + button.width + (edgeGapDp * fingerDp_);
}

std::optional<std::uint64_t> EdgeGuideChrome::revision() const {
    gpu2d::Fingerprint out;
    out.add(visible());
    out.add(keyboard_);
    out.add(body(TouchButton::Menu));
    return out.value();
}

std::unique_ptr<ChromePart> EdgeGuideChrome::part(const char* id,
                                                  const std::function<void()>& pressed) {
    return std::make_unique<ChromePart>(id, [this, &pressed](gpu2d::ui::ActContext& /*context*/) {
        until_.reset();
        if (pressed) {
            pressed();
        }
    });
}

std::unique_ptr<gpu2d::ui::Widget> EdgeGuideChrome::build(const gpu2d::ui::Theme& /*theme*/) {
    auto root = std::make_unique<ChromePanel>(
        [this](gpu2d::ui::Painter& painter) {
            if (!visible()) {
                return;
            }
            // Over a running game the buttons keep the default theme's glass.
            const GlassLook look = glassLook(theme::Palette{});
            painter_.paint(painter.canvas, TouchButton::Menu, body(TouchButton::Menu), frame_.dp,
                           look, painter.hovered == buttonId);
            if (keyboard_) {
                painter_.paint(painter.canvas, TouchButton::Keyboard, body(TouchButton::Keyboard),
                               frame_.dp, look, painter.hovered == keyboardId);
            }
        },
        [this](gpu2d::ui::PrintContext& context) {
            context.out.add(visible());
            context.out.add(keyboard_);
            context.out.add(body(TouchButton::Menu));
            context.out.add(frame_.dp);
        });
    if (!visible()) {
        return root;
    }
    root->part(part(buttonId, pressed_), onCanvas(body(TouchButton::Menu)));
    if (keyboard_) {
        root->part(part(keyboardId, keyboardPressed_), onCanvas(body(TouchButton::Keyboard)));
    }
    return root;
}

} // namespace opensu::ui
