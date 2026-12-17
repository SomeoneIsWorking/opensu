// motion_turn — how far a pad turned between two looks: its gyro rate taken at each motion report
// over the time since the one before, by the reports' own timestamps (a 32-bit microsecond clock
// that wraps), so the turn is as fine as the sensors report it, whatever the shell's frame rate.
// Gyro mouse (docs/plans/gyro-mouse-on-hold.md) reads it.
#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "motion.hpp"

namespace opensu::gamepad {

/// A turn in degrees about the motion node's x, y and z, as `Motion::gyro` gives them: x pitch,
/// y yaw and z roll on a pad laid out as SDL's sensors are.
struct Turn {
    std::array<double, 3> degrees{};

    bool operator==(const Turn&) const = default;
};

class TurnTally {
  public:
    /// A gap between reports longer than this counts as none: the sensors stopped, or a clock
    /// jumped.
    static constexpr std::uint32_t longestGapUs = 100'000;

    /// Takes one report: its rate over the time since the report before.
    void add(const Motion& report);
    /// The turn since the last call.
    [[nodiscard]] Turn take() noexcept;

  private:
    std::optional<std::uint32_t> last_;
    Turn turned_;
};

} // namespace opensu::gamepad
