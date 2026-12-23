#include "gyro_rest.hpp"

#include <algorithm>
#include <cstdlib>

namespace opensu::gamepad {

void GyroRestCapture::add(const Motion& motion) {
    if (count_ > 0 && motion.timestampUs == last_) {
        return;
    }
    last_ = motion.timestampUs;
    for (std::size_t axis = 0; axis < motion.gyro.size(); ++axis) {
        const std::int32_t value = motion.gyro.at(axis);
        sum_.at(axis) += value;
        low_.at(axis) = count_ == 0 ? value : std::min(low_.at(axis), value);
        high_.at(axis) = count_ == 0 ? value : std::max(high_.at(axis), value);
    }
    ++count_;
}

std::optional<GyroRest> GyroRestCapture::result() const {
    if (count_ < enough) {
        return std::nullopt;
    }
    GyroRest rest{};
    for (std::size_t axis = 0; axis < rest.size(); ++axis) {
        rest.at(axis) =
            static_cast<std::int32_t>(sum_.at(axis) / static_cast<std::int64_t>(count_));
        if (high_.at(axis) - low_.at(axis) > stillSpread || std::abs(rest.at(axis)) > mostDrift) {
            return std::nullopt;
        }
    }
    return rest;
}

} // namespace opensu::gamepad
