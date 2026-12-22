#include "stick_pointer.hpp"

#include <algorithm>
#include <cmath>

namespace opensu::input {
namespace {

/// The push of a stick standing at `x`, `y` on `gamepad::virtualStick`'s scale.
StickPush pushOf(std::int32_t x, std::int32_t y) {
    const double across = static_cast<double>(x) / gamepad::virtualStick.max;
    const double down = static_cast<double>(y) / gamepad::virtualStick.max;
    const double tilt = std::hypot(across, down);
    if (tilt <= stickMouseDeadzone) {
        return {};
    }
    const double past = std::min((tilt - stickMouseDeadzone) / (1.0 - stickMouseDeadzone), 1.0);
    return StickPush{across / tilt * past * past, down / tilt * past * past};
}

} // namespace

StickPush stickPush(const std::map<gamepad::Stick, StickMouse>& mice,
                    const std::map<std::string, gamepad::PadAxes>& axes) {
    StickPush total;
    for (const auto& [stick, mouse] : mice) {
        const double speed = static_cast<double>(mouse.speed) / 100.0;
        for (const auto& [pad, stand] : axes) {
            const gamepad::Sticks& at = stand.sticks;
            const StickPush push = stick == gamepad::Stick::Left ? pushOf(at.leftX, at.leftY)
                                                                 : pushOf(at.rightX, at.rightY);
            total.x += push.x * speed;
            total.y += push.y * speed;
        }
    }
    return total;
}

} // namespace opensu::input
