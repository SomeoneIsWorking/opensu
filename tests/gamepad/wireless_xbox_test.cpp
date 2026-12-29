// The wireless Xbox pad: its reports, its motors' report, and the ids it takes beside real pads.
#include <cstdint>
#include <cstdio>
#include <vector>

#include <linux/input.h>

#include "check.hpp"
#include "support/test_main.hpp"
#include "virtual_pad.hpp"
#include "xbox_report.hpp"

namespace {

using namespace opensu::gamepad;
using opensu::test::expect;

void theReportsSayWhatIsHeld() {
    XboxReport report;
    expect(report.input() ==
               XboxReport::Bytes{1, 0, 0x80, 0, 0x80, 0, 0x80, 0, 0x80, 0, 0, 0, 0, 0, 0, 0},
           "at rest the sticks are centred");
    expect(!report.apply({EV_KEY, BTN_START, 1}) && !report.apply({EV_ABS, ABS_RZ, 255}) &&
               !report.apply({EV_ABS, ABS_HAT0X, 1}) && !report.apply({EV_ABS, ABS_Y, -32768}) &&
               report.apply({EV_SYN, SYN_REPORT, 0}),
           "a report is due at the end of the events");
    expect(report.input() ==
               XboxReport::Bytes{1, 0, 0x80, 0, 0, 0, 0x80, 0, 0x80, 0, 0, 0xff, 3, 3, 0, 8},
           "Start, the right trigger, right on the hat and the stick up");
}

void theOutputReportIsTheMotors() {
    std::vector<std::uint8_t> output{3, 3, 0, 0, 100, 50, 0xff, 0, 0xff};
    expect(XboxReport::rumbleOf(output) == Rumble{.strong = 0xffff, .weak = 0x7fff},
           "percent becomes magnitude");
    output[0] = 1;
    expect(!XboxReport::rumbleOf(output), "another report sets none");
}

void idsStayClearOfRealPads() {
    using Kind = VirtualPad::Kind;
    expect(VirtualPad::wirelessXboxBeside({}) == Kind::XboxSeriesWireless, "the Series id first");
    expect(VirtualPad::wirelessXboxBeside({VirtualPad::idOf(Kind::XboxSeriesWireless)}) ==
               Kind::XboxOneWireless,
           "beside a real one, the Xbox One's");
    expect(!VirtualPad::wirelessXboxBeside({VirtualPad::idOf(Kind::XboxSeriesWireless),
                                            VirtualPad::idOf(Kind::XboxOneWireless)}),
           "none when both are taken");
}

} // namespace

int main() try {
    theReportsSayWhatIsHeld();
    theOutputReportIsTheMotors();
    idsStayClearOfRealPads();
    std::printf("wireless_xbox: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
