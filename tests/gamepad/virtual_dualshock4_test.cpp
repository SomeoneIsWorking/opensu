// The virtual DualShock 4: its reports as built, the motion's units, and the ids it takes beside
// real pads.
#include "dualshock4_report.hpp"
#include "virtual_pad.hpp"

#include <cstdio>

#include <linux/input-event-codes.h>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::gamepad::accelPerG;
using opensu::gamepad::DualShock4Report;
using opensu::gamepad::gyroPerDegree;
using opensu::gamepad::Motion;
using opensu::gamepad::PadEvent;
using opensu::gamepad::rescaled;
using opensu::gamepad::VirtualPad;
using opensu::test::expect;

std::int32_t le16(const DualShock4Report::Bytes& bytes, std::size_t at) {
    return static_cast<std::int16_t>(static_cast<std::uint16_t>(
        static_cast<unsigned>(bytes.at(at)) | (static_cast<unsigned>(bytes.at(at + 1)) << 8U)));
}

void reportsCarryTheControls() {
    DualShock4Report report;
    for (const PadEvent& event : {PadEvent{EV_KEY, BTN_SOUTH, 1}, PadEvent{EV_KEY, BTN_NORTH, 1},
                                  PadEvent{EV_ABS, ABS_X, 32767}, PadEvent{EV_ABS, ABS_Y, -32768},
                                  PadEvent{EV_ABS, ABS_Z, 200}, PadEvent{EV_ABS, ABS_HAT0X, 1},
                                  PadEvent{EV_ABS, ABS_HAT0Y, -1}}) {
        expect(!report.apply(event), "a report is due only at SYN_REPORT");
    }
    expect(report.apply({EV_SYN, SYN_REPORT, 0}), "SYN_REPORT makes a report due");
    const DualShock4Report::Bytes bytes = report.input();
    expect(bytes.size() == DualShock4Report::inputSize && bytes[0] == DualShock4Report::inputId,
           "report 1 is 64 bytes");
    expect(bytes[1] == 0xff && bytes[2] == 0x00 && bytes[3] == 0x80, "the sticks are bytes");
    expect((bytes[5] & 0x0fU) == 1, "right and up is the hat's up-right");
    expect((bytes[5] & 0x20U) != 0 && (bytes[5] & 0x10U) != 0,
           "A is Cross and xpad's X (BTN_NORTH) is Square");
    expect((bytes[6] & 0x04U) != 0 && bytes[8] == 200, "a pulled L2 is its bit and its travel");

    report.setMotion(Motion{.gyro = {64 * 100, -64 * 3, 0}, .accel = {0, accelPerG, -50}});
    const DualShock4Report::Bytes moved = report.input();
    expect(le16(moved, 13) == 100 && le16(moved, 15) == -3, "a gyro count is 64 kernel units");
    expect(le16(moved, 21) == accelPerG && le16(moved, 23) == -50,
           "an accel count is the kernel's unit");
    expect(rescaled(2 * 14, 14, gyroPerDegree) == 2 * gyroPerDegree,
           "another resolution is rescaled");
}

void calibrationMakesTheKernelsUnits() {
    const DualShock4Report::Mac mac{1, 2, 3, 4, 5, 6};
    const DualShock4Report::Bytes calibration = DualShock4Report::feature(0x02, mac);
    expect(calibration.size() == 37 && calibration[0] == 0x02, "calibration is report 2");
    // hid-playstation: speed_2x * 1024 / (|plus - bias| + |minus - bias|) per raw count.
    const std::int32_t speed2x = le16(calibration, 19) + le16(calibration, 21);
    const std::int32_t span = std::abs(le16(calibration, 7)) + std::abs(le16(calibration, 9));
    expect(speed2x * gyroPerDegree / span == 64, "a raw gyro count is 64 kernel units");
    expect(le16(calibration, 23) - le16(calibration, 25) == 2 * accelPerG,
           "a raw accel count is one kernel unit");
    const DualShock4Report::Bytes pairing = DualShock4Report::feature(0x12, mac);
    expect(pairing.size() == 16 && pairing[1] == 1 && pairing[6] == 6, "pairing carries the mac");
    expect(DualShock4Report::feature(0xa3, mac).size() == 49, "firmware info is 49 bytes");
    expect(DualShock4Report::feature(0x81, mac).empty(), "other features are refused");
}

void idsStayClearOfRealPads() {
    using Kind = VirtualPad::Kind;
    expect(VirtualPad::dualShock4Beside({}) == Kind::DualShock4, "the first DualShock 4 id");
    expect(VirtualPad::dualShock4Beside({VirtualPad::idOf(Kind::DualShock4)}) == Kind::DualShock4V2,
           "beside a real one with it, the second");
    expect(!VirtualPad::dualShock4Beside(
               {VirtualPad::idOf(Kind::DualShock4), VirtualPad::idOf(Kind::DualShock4V2)}),
           "none when both are taken");
    expect(VirtualPad::xboxBeside({}) == Kind::Xbox360, "the Xbox 360 id first");
    expect(VirtualPad::xboxBeside({VirtualPad::idOf(Kind::Xbox360)}) == Kind::XboxOne,
           "beside a real Xbox 360 pad (the ROG Ally's), the Xbox One id");
    expect(VirtualPad::xboxBeside({VirtualPad::idOf(Kind::Xbox360),
                                   VirtualPad::idOf(Kind::XboxOne)}) == Kind::XboxSeries,
           "beside both, the Xbox Series id");
    expect(VirtualPad::keptBeside({}) == Kind::XboxSeries,
           "the kept pads take the last id, apart from the made pads' Xbox 360");
    expect(VirtualPad::keptBeside({VirtualPad::idOf(Kind::XboxSeries)}) == Kind::XboxOne,
           "beside a real Xbox Series pad, the Xbox One id");
    expect(VirtualPad::keptBeside({VirtualPad::idOf(Kind::Xbox360)}) == Kind::XboxSeries,
           "beside a real Xbox 360 pad, still apart from the made pads' Xbox One");
    expect(
        !VirtualPad::keptBeside({VirtualPad::idOf(Kind::Xbox360), VirtualPad::idOf(Kind::XboxOne)}),
        "none when only the made pads' id is free");
}

} // namespace

int main() try {
    reportsCarryTheControls();
    calibrationMakesTheKernelsUnits();
    idsStayClearOfRealPads();
    std::printf("virtual_dualshock4: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
