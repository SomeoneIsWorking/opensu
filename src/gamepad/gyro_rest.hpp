// gyro_rest — what a pad's gyroscope reports while the pad lies still, measured so it can be taken
// off every reading (`PadCalibration::gyroRest`): a worn or cold sensor's turning that is not one.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "motion.hpp"

namespace opensu::gamepad {

/// How a gyroscope reads at rest, each axis in `Motion::gyro`'s units.
using GyroRest = std::array<std::int32_t, 3>;

/// Averages the readings of a pad put down.
class GyroRestCapture {
  public:
    /// The fewest readings a rest is taken from.
    static constexpr std::size_t enough = 20;
    /// How far apart the readings of a pad that lies still may be, and how fast one may seem to
    /// turn: any more is a pad in someone's hands.
    static constexpr std::int32_t stillSpread = 3 * gyroPerDegree;
    static constexpr std::int32_t mostDrift = 20 * gyroPerDegree;

    /// A reading before any rest is taken off it; the same one again counts once.
    void add(const Motion& motion);
    [[nodiscard]] std::size_t count() const noexcept {
        return count_;
    }
    /// The rest; nothing with too few readings or when the pad moved.
    [[nodiscard]] std::optional<GyroRest> result() const;

  private:
    std::array<std::int64_t, 3> sum_{};
    std::array<std::int32_t, 3> low_{};
    std::array<std::int32_t, 3> high_{};
    std::size_t count_{};
    std::uint64_t last_{};
};

} // namespace opensu::gamepad
