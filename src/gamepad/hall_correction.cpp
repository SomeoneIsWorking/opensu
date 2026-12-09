#include "hall_correction.hpp"

#include <algorithm>
#include <cmath>

namespace paintedwall::gamepad {
namespace {

/// Two pulls of travel stretched over three: the shift's two and the one the end cut off.
constexpr float stretchToEnd = 1.5f;

/// The rest offset counts in full at centre and fades out towards the edges.
float edgeGain(float value) {
    const float near = std::max(0.0f, 1.0f - std::abs(value));
    return near * near;
}

/// Takes out a shift of `pull`. The end the pull moves toward cuts the last `pull` of travel off,
/// so over twice that before the end the reading is stretched back to the end instead.
float withoutPull(float value, float pull) {
    const float knee = std::copysign(1.0f, pull) - 2.0f * pull;
    if (pull < 0.0f && value < knee) {
        return -1.0f + (value + 1.0f) * stretchToEnd;
    }
    if (pull > 0.0f && value > knee) {
        return 1.0f - (1.0f - value) * stretchToEnd;
    }
    return value - pull;
}

/// A stick inside `deadzone` of centre reads centred; past it, with `remap`, its travel is
/// stretched along its direction to the full circle, so the circle stays a circle.
void applyDeadzone(float& x, float& y, float deadzone, bool remap) {
    if (deadzone <= 0.0f || deadzone >= 1.0f) {
        return;
    }
    const float radius = std::hypot(x, y);
    if (radius < deadzone) {
        x = 0.0f;
        y = 0.0f;
    } else if (remap) {
        const float scale = (radius - deadzone) / (1.0f - deadzone) / radius;
        x *= scale;
        y *= scale;
    }
}

} // namespace

StickPositions unpulled(StickPositions sticks, float leftTrigger, const HallTerms& terms) {
    const float trigger = std::clamp(leftTrigger, 0.0f, 1.0f);
    float& leftX = sticks.leftX;
    float& rightX = sticks.rightX;
    leftX = std::clamp(withoutPull(leftX, terms.triggerPullX * trigger), -1.0f, 1.0f);
    leftX = std::clamp(leftX - terms.leftIdleX * edgeGain(leftX), -1.0f, 1.0f);
    rightX = std::clamp(rightX - terms.rightIdleX * edgeGain(rightX), -1.0f, 1.0f);
    return sticks;
}

StickPositions deadzoned(StickPositions sticks, const HallTerms& terms) {
    applyDeadzone(sticks.leftX, sticks.leftY, terms.leftDeadzone, terms.remapDeadzone);
    applyDeadzone(sticks.rightX, sticks.rightY, terms.rightDeadzone, terms.remapDeadzone);
    return sticks;
}

} // namespace paintedwall::gamepad
