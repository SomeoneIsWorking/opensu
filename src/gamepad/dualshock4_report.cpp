#include "dualshock4_report.hpp"

#include <algorithm>
#include <limits>

#include <linux/input-event-codes.h>

namespace opensu::gamepad {
namespace {

// Report 1's offsets (hid-playstation's dualshock4_input_report_usb).
constexpr std::size_t buttonsAt = 5;
constexpr std::size_t leftTriggerAt = 8;
constexpr std::size_t rightTriggerAt = 9;
constexpr std::size_t timestampAt = 10;
constexpr std::size_t gyroAt = 13;
constexpr std::size_t accelAt = 19;
constexpr std::size_t statusAt = 30;
constexpr std::size_t touchReportsAt = 33;
constexpr std::size_t touchPointSize = 4;
constexpr std::size_t touchReportSize = 9;

/// Cable in, battery full.
constexpr std::uint8_t fullOnCable = 0x1b;
/// A touch point's contact byte with its "not touching" bit set.
constexpr std::uint8_t noTouch = 0x80;

/// Calibration that makes a raw gyro count 1/16 degree per second (hid-playstation's 1024 per
/// degree, over 64) and a raw accel count 1/8192 g.
constexpr std::int16_t gyroPlus = 8000;
constexpr std::int16_t gyroSpeed = 500;
constexpr std::int32_t gyroPerCount = 64;
constexpr std::int16_t accelPlus = 8192;

// The button bits, byte 0 from bit 4 (bits 0 to 3 are the hat), then bytes 1 and 2.
constexpr std::uint32_t square = 1U << 4U;
constexpr std::uint32_t cross = 1U << 5U;
constexpr std::uint32_t circle = 1U << 6U;
constexpr std::uint32_t triangle = 1U << 7U;
constexpr std::uint32_t l1 = 1U << 8U;
constexpr std::uint32_t r1 = 1U << 9U;
constexpr std::uint32_t l2 = 1U << 10U;
constexpr std::uint32_t r2 = 1U << 11U;
constexpr std::uint32_t share = 1U << 12U;
constexpr std::uint32_t options = 1U << 13U;
constexpr std::uint32_t l3 = 1U << 14U;
constexpr std::uint32_t r3 = 1U << 15U;
constexpr std::uint32_t ps = 1U << 16U;

/// The DualShock 4 button of a virtual pad key; xpad's BTN_X (BTN_NORTH) is the west button.
std::uint32_t buttonOf(std::uint16_t code) {
    switch (code) {
    case BTN_SOUTH:
        return cross;
    case BTN_EAST:
        return circle;
    case BTN_NORTH:
        return square;
    case BTN_WEST:
        return triangle;
    case BTN_TL:
        return l1;
    case BTN_TR:
        return r1;
    case BTN_SELECT:
        return share;
    case BTN_START:
        return options;
    case BTN_THUMBL:
        return l3;
    case BTN_THUMBR:
        return r3;
    case BTN_MODE:
        return ps;
    default:
        return 0;
    }
}

/// The hat value for a d-pad direction: 0 up, clockwise to 7 up-left, 8 centred.
std::uint8_t hatOf(std::int32_t x, std::int32_t y) {
    constexpr std::uint8_t centred = 8;
    constexpr std::array<std::array<std::uint8_t, 3>, 3> byRowThenColumn{{
        {7, 0, 1},
        {6, centred, 2},
        {5, 4, 3},
    }};
    const auto at = [](std::int32_t v) {
        return static_cast<std::size_t>(std::clamp(v, -1, 1) + 1);
    };
    return byRowThenColumn.at(at(y)).at(at(x));
}

std::uint8_t stickByte(std::int32_t value) {
    const auto shifted = static_cast<std::uint32_t>(
        std::clamp(value, virtualStick.min, virtualStick.max) - virtualStick.min);
    return static_cast<std::uint8_t>(shifted >> 8U);
}

std::int16_t clamped16(std::int64_t value) {
    return static_cast<std::int16_t>(std::clamp<std::int64_t>(
        value, std::numeric_limits<std::int16_t>::min(), std::numeric_limits<std::int16_t>::max()));
}

void putLe16(DualShock4Report::Bytes& out, std::size_t at, std::int32_t value) {
    const auto bits = static_cast<std::uint16_t>(value);
    out.at(at) = static_cast<std::uint8_t>(bits & 0xffU);
    out.at(at + 1) = static_cast<std::uint8_t>(bits >> 8U);
}

constexpr std::uint8_t calibrationId = 0x02;
constexpr std::size_t calibrationSize = 37;
constexpr std::uint8_t pairingId = 0x12;
constexpr std::size_t pairingSize = 16;
constexpr std::uint8_t firmwareId = 0xa3;
constexpr std::size_t firmwareSize = 49;

// Report 1 declares a DualShock 4's controls, as Wine and Windows read them by usage; the vendor
// bytes after them are read raw by hid-playstation.
constexpr auto reportDescriptor = std::to_array<std::uint8_t>({
    0x05, 0x01,       // Usage Page (Generic Desktop)
    0x09, 0x05,       // Usage (Game Pad)
    0xa1, 0x01,       // Collection (Application)
    0x85, 0x01,       //   Report ID (1)
    0x09, 0x30,       //   Usage (X)
    0x09, 0x31,       //   Usage (Y)
    0x09, 0x32,       //   Usage (Z)
    0x09, 0x35,       //   Usage (Rz)
    0x15, 0x00,       //   Logical Minimum (0)
    0x26, 0xff, 0x00, //   Logical Maximum (255)
    0x75, 0x08,       //   Report Size (8)
    0x95, 0x04,       //   Report Count (4)
    0x81, 0x02,       //   Input (Data, Variable, Absolute)
    0x09, 0x39,       //   Usage (Hat Switch)
    0x25, 0x07,       //   Logical Maximum (7)
    0x35, 0x00,       //   Physical Minimum (0)
    0x46, 0x3b, 0x01, //   Physical Maximum (315)
    0x65, 0x14,       //   Unit (Degrees)
    0x75, 0x04,       //   Report Size (4)
    0x95, 0x01,       //   Report Count (1)
    0x81, 0x42,       //   Input (Data, Variable, Absolute, Null State)
    0x65, 0x00,       //   Unit (None)
    0x45, 0x00,       //   Physical Maximum (0)
    0x05, 0x09,       //   Usage Page (Button)
    0x19, 0x01,       //   Usage Minimum (1)
    0x29, 0x0e,       //   Usage Maximum (14)
    0x25, 0x01,       //   Logical Maximum (1)
    0x75, 0x01,       //   Report Size (1)
    0x95, 0x0e,       //   Report Count (14)
    0x81, 0x02,       //   Input (Data, Variable, Absolute)
    0x06, 0x00, 0xff, //   Usage Page (Vendor 0xFF00)
    0x09, 0x20,       //   Usage (0x20)
    0x25, 0x7f,       //   Logical Maximum (127)
    0x75, 0x06,       //   Report Size (6)
    0x95, 0x01,       //   Report Count (1)
    0x81, 0x02,       //   Input (Data, Variable, Absolute)
    0x05, 0x01,       //   Usage Page (Generic Desktop)
    0x09, 0x33,       //   Usage (Rx)
    0x09, 0x34,       //   Usage (Ry)
    0x26, 0xff, 0x00, //   Logical Maximum (255)
    0x75, 0x08,       //   Report Size (8)
    0x95, 0x02,       //   Report Count (2)
    0x81, 0x02,       //   Input (Data, Variable, Absolute)
    0x06, 0x00, 0xff, //   Usage Page (Vendor 0xFF00)
    0x09, 0x21,       //   Usage (0x21)
    0x95, 0x36,       //   Report Count (54)
    0x81, 0x02,       //   Input (Data, Variable, Absolute)
    0x85, 0x05,       //   Report ID (5)
    0x09, 0x22,       //   Usage (0x22)
    0x95, 0x1f,       //   Report Count (31)
    0x91, 0x02,       //   Output (Data, Variable, Absolute)
    0x85, 0x02,       //   Report ID (2)
    0x09, 0x24,       //   Usage (0x24)
    0x95, 0x24,       //   Report Count (36)
    0xb1, 0x02,       //   Feature (Data, Variable, Absolute)
    0x85, 0x12,       //   Report ID (0x12)
    0x09, 0x25,       //   Usage (0x25)
    0x95, 0x0f,       //   Report Count (15)
    0xb1, 0x02,       //   Feature (Data, Variable, Absolute)
    0x85, 0xa3,       //   Report ID (0xa3)
    0x09, 0x26,       //   Usage (0x26)
    0x95, 0x30,       //   Report Count (48)
    0xb1, 0x02,       //   Feature (Data, Variable, Absolute)
    0xc0,             // End Collection
});

/// hid-playstation's USB output report: id, flags, flags, reserved, right (weak) motor, left
/// (strong) motor, ...
constexpr std::uint8_t outputId = 0x05;
constexpr std::uint8_t motorFlag = 0x01;
constexpr std::size_t weakAt = 4;
constexpr std::size_t strongAt = 5;
/// A motor byte as a full-range magnitude.
constexpr std::uint16_t motorScale = 257;

} // namespace

std::int32_t rescaled(std::int32_t value, std::int32_t resolution, std::int32_t target) {
    if (resolution <= 0) {
        return value;
    }
    return static_cast<std::int32_t>(static_cast<std::int64_t>(value) * target / resolution);
}

std::optional<Rumble> DualShock4Report::rumbleOf(std::span<const std::uint8_t> output) {
    if (output.size() <= strongAt || output[0] != outputId || (output[1] & motorFlag) == 0) {
        return std::nullopt;
    }
    return Rumble{.strong = static_cast<std::uint16_t>(output[strongAt] * motorScale),
                  .weak = static_cast<std::uint16_t>(output[weakAt] * motorScale)};
}

std::span<const std::uint8_t> DualShock4Report::descriptor() {
    return reportDescriptor;
}

DualShock4Report::Bytes DualShock4Report::feature(std::uint8_t id, const Mac& mac) {
    Bytes out;
    if (id == calibrationId) {
        out.assign(calibrationSize, 0);
        // Gyro biases 0 (1, 3, 5); pitch, yaw and roll plus and minus (7 to 17).
        for (std::size_t at = 7; at <= 15; at += 4) {
            putLe16(out, at, gyroPlus);
            putLe16(out, at + 2, -gyroPlus);
        }
        putLe16(out, 19, gyroSpeed);
        putLe16(out, 21, gyroSpeed);
        // Accel x, y and z plus and minus (23 to 33).
        for (std::size_t at = 23; at <= 31; at += 4) {
            putLe16(out, at, accelPlus);
            putLe16(out, at + 2, -accelPlus);
        }
    } else if (id == pairingId) {
        out.assign(pairingSize, 0);
        std::ranges::copy(mac, out.begin() + 1);
    } else if (id == firmwareId) {
        out.assign(firmwareSize, 0);
        putLe16(out, 35, 0x0100);
        putLe16(out, 41, 0x0100);
    } else {
        return out;
    }
    out.front() = id;
    return out;
}

bool DualShock4Report::apply(const PadEvent& event) {
    if (event.type == EV_SYN) {
        return event.code == SYN_REPORT;
    }
    if (event.type == EV_KEY) {
        const std::uint32_t bit = buttonOf(event.code);
        buttons_ = event.value != 0 ? (buttons_ | bit) : (buttons_ & ~bit);
        return false;
    }
    if (event.type != EV_ABS) {
        return false;
    }
    switch (event.code) {
    case ABS_X:
        sticks_[0] = stickByte(event.value);
        break;
    case ABS_Y:
        sticks_[1] = stickByte(event.value);
        break;
    case ABS_RX:
        sticks_[2] = stickByte(event.value);
        break;
    case ABS_RY:
        sticks_[3] = stickByte(event.value);
        break;
    case ABS_Z:
        leftTrigger_ = static_cast<std::uint8_t>(std::clamp(event.value, 0, 255));
        break;
    case ABS_RZ:
        rightTrigger_ = static_cast<std::uint8_t>(std::clamp(event.value, 0, 255));
        break;
    case ABS_HAT0X:
        hatX_ = event.value;
        break;
    case ABS_HAT0Y:
        hatY_ = event.value;
        break;
    default:
        break;
    }
    return false;
}

void DualShock4Report::setMotion(const Motion& motion) {
    motion_ = motion;
}

DualShock4Report::Bytes DualShock4Report::input() const {
    Bytes out(inputSize, 0);
    out[0] = inputId;
    std::ranges::copy(sticks_, out.begin() + 1);
    std::uint32_t buttons = buttons_;
    buttons |= leftTrigger_ > 0 ? l2 : 0;
    buttons |= rightTrigger_ > 0 ? r2 : 0;
    out[buttonsAt] = static_cast<std::uint8_t>((buttons & 0xf0U) | hatOf(hatX_, hatY_));
    out[buttonsAt + 1] = static_cast<std::uint8_t>(buttons >> 8U);
    out[buttonsAt + 2] = static_cast<std::uint8_t>(buttons >> 16U);
    out[leftTriggerAt] = leftTrigger_;
    out[rightTriggerAt] = rightTrigger_;
    // The sensor clock counts 16/3 microseconds.
    putLe16(out, timestampAt, static_cast<std::int32_t>((motion_.timestampUs * 3 / 16) & 0xffffU));
    for (std::size_t axis = 0; axis < 3; ++axis) {
        putLe16(out, gyroAt + (2 * axis), clamped16(motion_.gyro.at(axis) / gyroPerCount));
        putLe16(out, accelAt + (2 * axis), clamped16(motion_.accel.at(axis)));
    }
    out[statusAt] = fullOnCable;
    for (std::size_t report = 0; report < 3; ++report) {
        // Each report: its timestamp, then two points.
        const std::size_t points = touchReportsAt + 1 + (report * touchReportSize) + 1;
        out.at(points) = noTouch;
        out.at(points + touchPointSize) = noTouch;
    }
    return out;
}

} // namespace opensu::gamepad
