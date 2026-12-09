// hall_correction — undoes the ROG Ally's hall-effect interference: the left trigger's magnet pulls
// the left stick's x axis as it is pressed, and both sticks rest off centre. The left stick's x is
// moved back by the trigger's travel, each stick's rest offset is taken out near centre, and a
// round deadzone remapped to the full travel hides what is left.
#pragma once

namespace paintedwall::gamepad {

/// The correction's terms, as fractions of a stick's half travel.
struct HallTerms {
    /// Where the left and right sticks' x rests uncorrected.
    float leftIdleX{-0.15f};
    float rightIdleX{0.10f};
    /// How far a fully pressed left trigger pulls the left stick's x.
    float triggerPullX{-0.28f};
    /// Within these of centre a stick reads centred.
    float leftDeadzone{0.15f};
    float rightDeadzone{0.05f};
    /// Travel past the deadzone is stretched to the full range, so no step shows at its edge.
    bool remapDeadzone{true};

    friend bool operator==(const HallTerms&, const HallTerms&) = default;
};

/// Both sticks, each axis from -1 to 1.
struct StickPositions {
    float leftX{};
    float leftY{};
    float rightX{};
    float rightY{};

    friend bool operator==(const StickPositions&, const StickPositions&) = default;
};

/// `sticks` with the left trigger's pull, at `leftTrigger` (0 to 1), and the rest offsets taken
/// out.
[[nodiscard]] StickPositions unpulled(StickPositions sticks, float leftTrigger,
                                      const HallTerms& terms);
/// `sticks` with each stick's deadzone taken out round its centre, the rest stretched along its
/// direction to the full circle.
[[nodiscard]] StickPositions deadzoned(StickPositions sticks, const HallTerms& terms);

} // namespace paintedwall::gamepad
