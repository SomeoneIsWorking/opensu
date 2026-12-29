// xbox_report — an Xbox pad's reports over Bluetooth, as the kernel's hid-microsoft reads them: the
// input report built from the virtual pad's events (xpad's codes and ranges) and the rumble its
// output report carries; and the reports of a motion device beside it, in `Motion`'s units, which
// hid-generic reads.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "motion.hpp"
#include "pad_rumble.hpp"
#include "pad_translator.hpp"

namespace opensu::gamepad {

class XboxReport {
  public:
    using Bytes = std::vector<std::uint8_t>;

    /// The HID report descriptor: report 1 in, 3 out.
    [[nodiscard]] static std::span<const std::uint8_t> descriptor();
    /// The motion device's: report 1, accelerometer x y z then gyro x y z.
    [[nodiscard]] static std::span<const std::uint8_t> motionDescriptor();

    /// The motors' state an output report (3) sets; nothing for another report.
    [[nodiscard]] static std::optional<Rumble> rumbleOf(std::span<const std::uint8_t> output);

    /// Takes one of the virtual pad's events; true at its SYN_REPORT, when a report is due.
    bool apply(const PadEvent& event);
    /// Input report 1 for where everything stands now.
    [[nodiscard]] Bytes input() const;
    /// The motion device's report for `motion`.
    [[nodiscard]] static Bytes motionInput(const Motion& motion);

  private:
    /// Left x and y, right x and y.
    std::array<std::int32_t, 4> sticks_{};
    std::int32_t leftTrigger_{0};
    std::int32_t rightTrigger_{0};
    std::int32_t hatX_{0};
    std::int32_t hatY_{0};
    std::uint32_t buttons_{0};
};

} // namespace opensu::gamepad
