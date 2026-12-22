// stick_pointer — the stick mouse (docs/plans/stick-as-mouse.md): how fast the sticks a mapping
// makes the mouse (`StickMouse`) push it, from where each pad's sticks stand. A stick near its
// centre pushes nothing, and past that the push grows with the square of the tilt, so a small tilt
// aims and a full one crosses the screen. Pure: `app::PadMouse` turns the push into motion.
#pragma once

#include <map>
#include <string>

#include "button_map.hpp"
#include "gamepad/pad_translator.hpp"

namespace opensu::input {

/// How far from its centre, as a share of its travel, a stick starts to push.
inline constexpr double stickMouseDeadzone = 0.15;

/// How fast the mouse is pushed, right and down positive: 1 is a full tilt at 100 percent.
struct StickPush {
    double x{0.0};
    double y{0.0};

    bool operator==(const StickPush&) const = default;
};

/// The push of the sticks in `mice` over every pad in `axes`, by `PadInfo::id`.
[[nodiscard]] StickPush stickPush(const std::map<gamepad::Stick, StickMouse>& mice,
                                  const std::map<std::string, gamepad::PadAxes>& axes);

} // namespace opensu::input
