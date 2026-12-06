// dualshock4_report — a USB DualShock 4's reports as hid-playstation and SDL read them: the input
// report built from the virtual pad's events (xpad's codes and ranges) and a pad's motion, and the
// feature reports a driver asks for while it binds, and the rumble its output report carries.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "pad_rumble.hpp"
#include "pad_translator.hpp"

namespace paintedwall::gamepad {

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

/// `value` read on an axis of `resolution` units into one of `target` units; a resolution of 0
/// (unknown) is taken as `target`.
[[nodiscard]] std::int32_t rescaled(std::int32_t value, std::int32_t resolution,
                                    std::int32_t target);

class DualShock4Report {
  public:
    using Bytes = std::vector<std::uint8_t>;
    /// The pad's address as hid-playstation stores it, last octet first.
    using Mac = std::array<std::uint8_t, 6>;

    static constexpr std::uint8_t inputId = 0x01;
    static constexpr std::size_t inputSize = 64;

    /// The HID report descriptor: report 1 in, 5 out, features 0x02, 0x12 and 0xa3.
    [[nodiscard]] static std::span<const std::uint8_t> descriptor();

    /// Feature report `id` as a USB DualShock 4 answers it, for the pad at `mac`: calibration
    /// (0x02) that makes a raw gyro count 1/16 degree per second and a raw accel count 1/8192 g,
    /// pairing (0x12) and firmware (0xa3); empty for another id.
    [[nodiscard]] static Bytes feature(std::uint8_t id, const Mac& mac);

    /// The motors' state an output report (5) sets; nothing when it sets none.
    [[nodiscard]] static std::optional<Rumble> rumbleOf(std::span<const std::uint8_t> output);

    /// Takes one of the virtual pad's events; true at its SYN_REPORT, when a report is due.
    bool apply(const PadEvent& event);
    void setMotion(const Motion& motion);

    /// Input report 1 for where everything stands now.
    [[nodiscard]] Bytes input() const;

  private:
    std::array<std::uint8_t, 4> sticks_{0x80, 0x80, 0x80, 0x80};
    std::uint8_t leftTrigger_{0};
    std::uint8_t rightTrigger_{0};
    std::int32_t hatX_{0};
    std::int32_t hatY_{0};
    std::uint32_t buttons_{0};
    Motion motion_;
};

} // namespace paintedwall::gamepad
