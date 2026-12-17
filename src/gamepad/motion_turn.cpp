#include "motion_turn.hpp"

#include <utility>

namespace opensu::gamepad {

void TurnTally::add(const Motion& report) {
    const auto stamp = static_cast<std::uint32_t>(report.timestampUs);
    const std::optional<std::uint32_t> last = std::exchange(last_, stamp);
    if (!last) {
        return;
    }
    // Unsigned subtraction carries the clock across its wrap.
    const std::uint32_t gap = stamp - *last;
    if (gap == 0 || gap > longestGapUs) {
        return;
    }
    const double seconds = static_cast<double>(gap) / 1'000'000.0;
    for (std::size_t axis = 0; axis < turned_.degrees.size(); ++axis) {
        turned_.degrees.at(axis) +=
            static_cast<double>(report.gyro.at(axis)) / gyroPerDegree * seconds;
    }
}

Turn TurnTally::take() noexcept {
    return std::exchange(turned_, Turn{});
}

} // namespace opensu::gamepad
