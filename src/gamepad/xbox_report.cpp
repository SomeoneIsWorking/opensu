#include "xbox_report.hpp"

#include <algorithm>

#include <linux/input-event-codes.h>

namespace opensu::gamepad {
namespace {

constexpr std::uint8_t inputId = 0x01;
constexpr std::uint8_t outputId = 0x03;

/// The pad as Microsoft's Bluetooth pads describe themselves: sticks of 16 bits, triggers of 10, a
/// hat, 15 buttons whose numbers the kernel reads as BTN_GAMEPAD onwards, and the motors.
constexpr auto padDescriptor = std::to_array<std::uint8_t>({
    0x05, 0x01,                   // Usage Page (0x1)
    0x09, 0x05,                   // Usage (0x5)
    0xa1, 0x01,                   // Collection (0x1)
    0x85, 0x01,                   // Report ID (1)
    0x09, 0x01,                   // Usage (0x1)
    0xa1, 0x00,                   // Collection (0x0)
    0x09, 0x30,                   // Usage (0x30)
    0x09, 0x31,                   // Usage (0x31)
    0x15, 0x00,                   // Logical Minimum (0)
    0x27, 0xff, 0xff, 0x00, 0x00, // Logical Maximum (65535)
    0x95, 0x02,                   // Report Count (2)
    0x75, 0x10,                   // Report Size (16)
    0x81, 0x02,                   // Input (0x2)
    0xc0,                         // End Collection
    0x09, 0x01,                   // Usage (0x1)
    0xa1, 0x00,                   // Collection (0x0)
    0x09, 0x32,                   // Usage (0x32)
    0x09, 0x35,                   // Usage (0x35)
    0x15, 0x00,                   // Logical Minimum (0)
    0x27, 0xff, 0xff, 0x00, 0x00, // Logical Maximum (65535)
    0x95, 0x02,                   // Report Count (2)
    0x75, 0x10,                   // Report Size (16)
    0x81, 0x02,                   // Input (0x2)
    0xc0,                         // End Collection
    0x05, 0x02,                   // Usage Page (0x2)
    0x09, 0xc5,                   // Usage (0xc5)
    0x15, 0x00,                   // Logical Minimum (0)
    0x26, 0xff, 0x03,             // Logical Maximum (1023)
    0x95, 0x01,                   // Report Count (1)
    0x75, 0x0a,                   // Report Size (10)
    0x81, 0x02,                   // Input (0x2)
    0x15, 0x00,                   // Logical Minimum (0)
    0x25, 0x00,                   // Logical Maximum (0)
    0x75, 0x06,                   // Report Size (6)
    0x95, 0x01,                   // Report Count (1)
    0x81, 0x03,                   // Input (0x3)
    0x05, 0x02,                   // Usage Page (0x2)
    0x09, 0xc4,                   // Usage (0xc4)
    0x15, 0x00,                   // Logical Minimum (0)
    0x26, 0xff, 0x03,             // Logical Maximum (1023)
    0x95, 0x01,                   // Report Count (1)
    0x75, 0x0a,                   // Report Size (10)
    0x81, 0x02,                   // Input (0x2)
    0x15, 0x00,                   // Logical Minimum (0)
    0x25, 0x00,                   // Logical Maximum (0)
    0x75, 0x06,                   // Report Size (6)
    0x95, 0x01,                   // Report Count (1)
    0x81, 0x03,                   // Input (0x3)
    0x05, 0x01,                   // Usage Page (0x1)
    0x09, 0x39,                   // Usage (0x39)
    0x15, 0x01,                   // Logical Minimum (1)
    0x25, 0x08,                   // Logical Maximum (8)
    0x35, 0x00,                   // Physical Minimum (0)
    0x46, 0x3b, 0x01,             // Physical Maximum (315)
    0x66, 0x14, 0x00,             // Unit (0x14)
    0x75, 0x04,                   // Report Size (4)
    0x95, 0x01,                   // Report Count (1)
    0x81, 0x42,                   // Input (0x42)
    0x75, 0x04,                   // Report Size (4)
    0x95, 0x01,                   // Report Count (1)
    0x15, 0x00,                   // Logical Minimum (0)
    0x25, 0x00,                   // Logical Maximum (0)
    0x35, 0x00,                   // Physical Minimum (0)
    0x45, 0x00,                   // Physical Maximum (0)
    0x65, 0x00,                   // Unit (0x0)
    0x81, 0x03,                   // Input (0x3)
    0x05, 0x09,                   // Usage Page (0x9)
    0x19, 0x01,                   // Usage Minimum (0x1)
    0x29, 0x0f,                   // Usage Maximum (0xf)
    0x15, 0x00,                   // Logical Minimum (0)
    0x25, 0x01,                   // Logical Maximum (1)
    0x75, 0x01,                   // Report Size (1)
    0x95, 0x0f,                   // Report Count (15)
    0x81, 0x02,                   // Input (0x2)
    0x15, 0x00,                   // Logical Minimum (0)
    0x25, 0x00,                   // Logical Maximum (0)
    0x75, 0x01,                   // Report Size (1)
    0x95, 0x01,                   // Report Count (1)
    0x81, 0x03,                   // Input (0x3)
    0x05, 0x0f,                   // Usage Page (0xf)
    0x09, 0x21,                   // Usage (0x21)
    0xa1, 0x02,                   // Collection (0x2)
    0x85, 0x03,                   // Report ID (3)
    0x09, 0x97,                   // Usage (0x97)
    0x15, 0x00,                   // Logical Minimum (0)
    0x25, 0x01,                   // Logical Maximum (1)
    0x75, 0x04,                   // Report Size (4)
    0x95, 0x01,                   // Report Count (1)
    0x91, 0x02,                   // Output (0x2)
    0x15, 0x00,                   // Logical Minimum (0)
    0x25, 0x00,                   // Logical Maximum (0)
    0x75, 0x04,                   // Report Size (4)
    0x95, 0x01,                   // Report Count (1)
    0x91, 0x03,                   // Output (0x3)
    0x09, 0x70,                   // Usage (0x70)
    0x15, 0x00,                   // Logical Minimum (0)
    0x25, 0x64,                   // Logical Maximum (100)
    0x75, 0x08,                   // Report Size (8)
    0x95, 0x04,                   // Report Count (4)
    0x91, 0x02,                   // Output (0x2)
    0x09, 0x50,                   // Usage (0x50)
    0x66, 0x01, 0x10,             // Unit (0x1001)
    0x55, 0x0e,                   // Unit Exponent (0xe)
    0x15, 0x00,                   // Logical Minimum (0)
    0x26, 0xff, 0x00,             // Logical Maximum (255)
    0x75, 0x08,                   // Report Size (8)
    0x95, 0x01,                   // Report Count (1)
    0x91, 0x02,                   // Output (0x2)
    0x09, 0xa7,                   // Usage (0xa7)
    0x15, 0x00,                   // Logical Minimum (0)
    0x26, 0xff, 0x00,             // Logical Maximum (255)
    0x75, 0x08,                   // Report Size (8)
    0x95, 0x01,                   // Report Count (1)
    0x91, 0x02,                   // Output (0x2)
    0x65, 0x00,                   // Unit (0x0)
    0x55, 0x00,                   // Unit Exponent (0x0)
    0x09, 0x7c,                   // Usage (0x7c)
    0x15, 0x00,                   // Logical Minimum (0)
    0x26, 0xff, 0x00,             // Logical Maximum (255)
    0x75, 0x08,                   // Report Size (8)
    0x95, 0x01,                   // Report Count (1)
    0x91, 0x02,                   // Output (0x2)
    0xc0,                         // End Collection
    0xc0,                         // End Collection
});

/// `Motion`'s units as the ranges say them: 8192 counts a g and 1024 a degree a second, which the
/// kernel works out as counts a millimetre and counts a radian.
constexpr auto motionAxes = std::to_array<std::uint8_t>({
    0x05, 0x01,                   // Usage Page (0x1)
    0x09, 0x08,                   // Usage (0x8)
    0xa1, 0x01,                   // Collection (0x1)
    0x85, 0x01,                   // Report ID (1)
    0x09, 0x30,                   // Usage (0x30)
    0x09, 0x31,                   // Usage (0x31)
    0x09, 0x32,                   // Usage (0x32)
    0x17, 0x00, 0x80, 0xff, 0xff, // Logical Minimum (-32768)
    0x27, 0x00, 0x80, 0x00, 0x00, // Logical Maximum (32768)
    0x37, 0xfc, 0xff, 0xff, 0xff, // Physical Minimum (-4)
    0x47, 0x04, 0x00, 0x00, 0x00, // Physical Maximum (4)
    0x65, 0x11,                   // Unit (0x11)
    0x55, 0x0f,                   // Unit Exponent (0xf)
    0x75, 0x20,                   // Report Size (32)
    0x95, 0x03,                   // Report Count (3)
    0x81, 0x02,                   // Input (0x2)
    0x09, 0x33,                   // Usage (0x33)
    0x09, 0x34,                   // Usage (0x34)
    0x09, 0x35,                   // Usage (0x35)
    0x17, 0x00, 0xc0, 0xe0, 0xff, // Logical Minimum (-2048000)
    0x27, 0x00, 0x40, 0x1f, 0x00, // Logical Maximum (2048000)
    0x37, 0x30, 0xf8, 0xff, 0xff, // Physical Minimum (-2000)
    0x47, 0xd0, 0x07, 0x00, 0x00, // Physical Maximum (2000)
    0x65, 0x12,                   // Unit (0x12)
    0x55, 0x00,                   // Unit Exponent (0x0)
    0x75, 0x20,                   // Report Size (32)
    0x95, 0x03,                   // Report Count (3)
    0x81, 0x02,                   // Input (0x2)
    0xc0,                         // End Collection
});

/// The values the ranges above end at.
constexpr std::int32_t accelMost = 4 * accelPerG;
constexpr std::int32_t gyroMost = 2000 * gyroPerDegree;

/// xpad's trigger reaches 255, this one 1023.
constexpr std::int32_t triggerMost = 1023;
constexpr std::int32_t xpadTriggerMost = 255;
constexpr std::int32_t stickCentre = 32768;

/// The hat's eight directions clockwise from up, 1 to 8, by row (up, none, down) and column.
constexpr std::array<std::array<std::uint8_t, 3>, 3> hats{{{8, 1, 2}, {7, 0, 3}, {6, 5, 4}}};

/// hid-microsoft's output report: id, which motors, triggers' two, strong and weak in percent, ...
constexpr std::size_t strongAt = 4;
constexpr std::size_t weakAt = 5;
constexpr std::int32_t fullPercent = 100;
constexpr std::int32_t fullMagnitude = 0xffff;

void put16(XboxReport::Bytes& out, std::int32_t value) {
    const auto bits = static_cast<std::uint32_t>(value);
    out.push_back(static_cast<std::uint8_t>(bits));
    out.push_back(static_cast<std::uint8_t>(bits >> 8U));
}

void put32(XboxReport::Bytes& out, std::int32_t value) {
    put16(out, value);
    put16(out, static_cast<std::int32_t>(static_cast<std::uint32_t>(value) >> 16U));
}

std::uint16_t magnitudeOf(std::uint8_t percent) {
    return static_cast<std::uint16_t>(std::min<std::int32_t>(percent, fullPercent) * fullMagnitude /
                                      fullPercent);
}

std::int32_t triggerOf(std::int32_t value) {
    return std::clamp(value, 0, xpadTriggerMost) * triggerMost / xpadTriggerMost;
}

} // namespace

std::span<const std::uint8_t> XboxReport::descriptor() {
    return padDescriptor;
}

std::span<const std::uint8_t> XboxReport::motionDescriptor() {
    return motionAxes;
}

std::optional<Rumble> XboxReport::rumbleOf(std::span<const std::uint8_t> output) {
    if (output.size() <= weakAt || output[0] != outputId) {
        return std::nullopt;
    }
    return Rumble{.strong = magnitudeOf(output[strongAt]), .weak = magnitudeOf(output[weakAt])};
}

bool XboxReport::apply(const PadEvent& event) {
    if (event.type == EV_SYN) {
        return event.code == SYN_REPORT;
    }
    if (event.type == EV_KEY) {
        if (event.code >= BTN_GAMEPAD && event.code <= BTN_THUMBR) {
            const std::uint32_t bit = 1U << static_cast<std::uint32_t>(event.code - BTN_GAMEPAD);
            buttons_ = event.value != 0 ? (buttons_ | bit) : (buttons_ & ~bit);
        }
        return false;
    }
    if (event.type != EV_ABS) {
        return false;
    }
    switch (event.code) {
    case ABS_X:
        sticks_[0] = event.value;
        break;
    case ABS_Y:
        sticks_[1] = event.value;
        break;
    case ABS_RX:
        sticks_[2] = event.value;
        break;
    case ABS_RY:
        sticks_[3] = event.value;
        break;
    case ABS_Z:
        leftTrigger_ = triggerOf(event.value);
        break;
    case ABS_RZ:
        rightTrigger_ = triggerOf(event.value);
        break;
    case ABS_HAT0X:
        hatX_ = std::clamp(event.value, -1, 1);
        break;
    case ABS_HAT0Y:
        hatY_ = std::clamp(event.value, -1, 1);
        break;
    default:
        break;
    }
    return false;
}

XboxReport::Bytes XboxReport::input() const {
    Bytes out{inputId};
    for (const std::int32_t stick : sticks_) {
        put16(out, std::clamp(stick + stickCentre, 0, 0xffff));
    }
    put16(out, leftTrigger_);
    put16(out, rightTrigger_);
    out.push_back(
        hats.at(static_cast<std::size_t>(hatY_ + 1)).at(static_cast<std::size_t>(hatX_ + 1)));
    put16(out, static_cast<std::int32_t>(buttons_));
    return out;
}

XboxReport::Bytes XboxReport::motionInput(const Motion& motion) {
    Bytes out{inputId};
    for (const std::int32_t accel : motion.accel) {
        put32(out, std::clamp(accel, -accelMost, accelMost));
    }
    for (const std::int32_t gyro : motion.gyro) {
        put32(out, std::clamp(gyro, -gyroMost, gyroMost));
    }
    return out;
}

} // namespace opensu::gamepad
