// trigger_pulls — how far a pad's triggers are pulled as it is played: `PullTally` keeps the
// farthest raw reading of each pull, and `followPulls` brings a calibrated trigger's full travel
// after pulls that end lower as its sensor weakens, and back up when they do not.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "pad_calibration.hpp"

namespace opensu::gamepad {

/// The farthest raw reading of each pull of the left and right trigger.
using TriggerPulls = std::array<std::vector<std::int32_t>, 2>;

class PullTally {
  public:
    /// The pad's axes at its latest report.
    void add(const RawAxes& raw);
    /// The pulls ended since the last call.
    [[nodiscard]] TriggerPulls take();

  private:
    /// The farthest reading of the pull under way.
    std::array<std::optional<std::int32_t>, 2> pulling_;
    TriggerPulls ended_;
};

/// What following a calibrated trigger keeps from one game to the next.
struct FollowedTrigger {
    /// Its full travel as the player calibrated it, and as last followed.
    std::int32_t calibrated{};
    std::int32_t followed{};
    /// The full travel the pulls of the game before gave.
    std::optional<std::int32_t> before;

    friend bool operator==(const FollowedTrigger&, const FollowedTrigger&) = default;
};

/// The pulls a game needs before they say anything of the trigger.
inline constexpr std::size_t pullsNeeded = 40;

/// The full travel of a trigger calibrated as `axis` after a game with `pulls`: what the farther
/// reaching of the last two games gives, so one played with light pulls moves nothing, at most the
/// calibrated one and never under a third of it.
[[nodiscard]] std::int32_t followPulls(FollowedTrigger& trigger, const AxisCalibration& axis,
                                       const std::vector<std::int32_t>& pulls);

} // namespace opensu::gamepad
