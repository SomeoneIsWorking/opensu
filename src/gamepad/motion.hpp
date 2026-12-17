// motion — a pad's motion sensors as one sample, in the units hid-playstation's DualShock 4 motion
// node reports, which openSU's own pads and remote play carry it in.
#pragma once

#include <array>
#include <cstdint>

namespace opensu::gamepad {

/// Motion in hid-playstation's units: rotation in 1/1024 degree per second, acceleration in
/// 1/8192 g, x y z as its motion node reports them.
struct Motion {
    std::array<std::int32_t, 3> gyro{};
    std::array<std::int32_t, 3> accel{};
    std::uint64_t timestampUs{};

    bool operator==(const Motion&) const = default;
};

inline constexpr std::int32_t gyroPerDegree = 1024;
inline constexpr std::int32_t accelPerG = 8192;

} // namespace opensu::gamepad
