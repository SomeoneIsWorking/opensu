#include "trigger_pulls.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace opensu::gamepad {
namespace {

/// The left and right triggers among `RawAxes`.
constexpr std::array<std::size_t, 2> triggerAxes{2, 5};
/// A pull begins past the first share of the trigger's range and ends under the second.
constexpr double pullBegins = 0.12;
constexpr double pullEnds = 0.06;
/// The pulls kept until they are taken.
constexpr std::size_t keptPulls = 1 << 14;
/// The least share of the calibrated travel a trigger is followed to.
constexpr double leastFollowed = 1.0 / 3.0;
/// A change under this share of the travel is not worth writing.
constexpr double worthMoving = 0.03;

} // namespace

void PullTally::add(const RawAxes& raw) {
    for (std::size_t side = 0; side < triggerAxes.size(); ++side) {
        const AxisRange range = raw.range.at(triggerAxes.at(side));
        const std::int32_t value = raw.value.at(triggerAxes.at(side));
        const double span = static_cast<double>(range.max) - range.min;
        if (span <= 0.0) {
            continue;
        }
        const double share = (static_cast<double>(value) - range.min) / span;
        std::optional<std::int32_t>& pulling = pulling_.at(side);
        if (pulling) {
            pulling = std::max(*pulling, value);
            if (share < pullEnds) {
                if (ended_.at(side).size() < keptPulls) {
                    ended_.at(side).push_back(*pulling);
                }
                pulling.reset();
            }
        } else if (share > pullBegins) {
            pulling = value;
        }
    }
}

TriggerPulls PullTally::take() {
    return std::exchange(ended_, {});
}

std::int32_t followPulls(FollowedTrigger& trigger, const AxisCalibration& axis,
                         const std::vector<std::int32_t>& pulls) {
    if (trigger.followed != axis.high) {
        // Calibrated since.
        trigger = {.calibrated = axis.high, .followed = axis.high, .before = std::nullopt};
    }
    if (pulls.size() < pullsNeeded) {
        return axis.high;
    }
    const std::int32_t now = triggerFull(pulls, axis.rest);
    const std::optional<std::int32_t> before = std::exchange(trigger.before, now);
    if (!before) {
        return axis.high;
    }
    const double travel = static_cast<double>(trigger.calibrated) - axis.rest;
    const auto least = static_cast<std::int32_t>(std::lround(axis.rest + leastFollowed * travel));
    const std::int32_t full = std::clamp(std::max(now, *before), least, trigger.calibrated);
    if (std::abs(full - axis.high) >= worthMoving * travel) {
        trigger.followed = full;
    }
    return trigger.followed;
}

} // namespace opensu::gamepad
