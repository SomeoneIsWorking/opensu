#include "edge_guide_chrome.hpp"

#include "gpu2d/fingerprint.hpp"

#include "hud.hpp"

namespace opensu::ui {

namespace {

/// The room between the button and the edge, in finger dp.
constexpr float edgeGapDp = 8.0F;
constexpr const char* buttonId = "edge-guide/menu";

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

Rect EdgeGuideChrome::body() const noexcept {
    const float size = touchButtonDp * fingerDp_;
    return Rect{safeLeft_ + (edgeGapDp * fingerDp_), (frame_.height - size) * 0.5F, size, size};
}

float EdgeGuideChrome::band() const noexcept {
    if (!visible()) {
        return input::edgeSwipeStartDp * fingerDp_;
    }
    const Rect button = body();
    return button.x + button.width + (edgeGapDp * fingerDp_);
}

std::optional<std::uint64_t> EdgeGuideChrome::revision() const {
    gpu2d::Fingerprint out;
    out.add(visible());
    out.add(body());
    return out.value();
}

std::unique_ptr<gpu2d::ui::Widget> EdgeGuideChrome::build(const gpu2d::ui::Theme& /*theme*/) {
    auto root = std::make_unique<ChromePanel>(
        [this](gpu2d::ui::Painter& painter) {
            if (visible()) {
                // Over a running game the button keeps the default theme's glass.
                painter_.paint(painter.canvas, TouchButton::Menu, body(), frame_.dp,
                               glassLook(theme::Palette{}), painter.hovered == buttonId);
            }
        },
        [this](gpu2d::ui::PrintContext& context) {
            context.out.add(visible());
            context.out.add(body());
            context.out.add(frame_.dp);
        });
    if (!visible()) {
        return root;
    }
    root->part(std::make_unique<ChromePart>(buttonId,
                                            [this](gpu2d::ui::ActContext& /*context*/) {
                                                until_.reset();
                                                if (pressed_) {
                                                    pressed_();
                                                }
                                            }),
               onCanvas(body()));
    return root;
}

} // namespace opensu::ui
