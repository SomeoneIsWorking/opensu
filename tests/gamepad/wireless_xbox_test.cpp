// The wireless Xbox pad: its reports, the pad and motion node an ordinary kernel makes of it, and
// the rumble a program plays on it.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "check.hpp"
#include "evdev_device.hpp"
#include "support/test_main.hpp"
#include "virtual_pad.hpp"
#include "xbox_report.hpp"

namespace {

using namespace opensu::gamepad;
using namespace std::chrono_literals;
using opensu::test::expect;
namespace fs = std::filesystem;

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

std::string firstLine(const fs::path& file) {
    std::ifstream in{file};
    std::string line;
    std::getline(in, line);
    return line;
}

/// The other input device with `pad`'s unique id.
std::optional<fs::path> motionBeside(const fs::path& pad) {
    const fs::path inputs{"/sys/class/input"};
    const std::string uniq = firstLine(inputs / pad.filename() / "device" / "uniq");
    const auto deadline = std::chrono::steady_clock::now() + 2s;
    while (std::chrono::steady_clock::now() < deadline) {
        for (const auto& entry : fs::directory_iterator{inputs}) {
            const fs::path node = entry.path().filename();
            if (node.string().starts_with("event") && node != pad.filename() &&
                firstLine(entry.path() / "device" / "uniq") == uniq) {
                return fs::path{"/dev/input"} / node;
            }
        }
        std::this_thread::sleep_for(10ms);
    }
    return std::nullopt;
}

bool readUntil(EvdevDevice& device, std::vector<PadEvent>& read, const PadEvent& wanted) {
    const auto deadline = std::chrono::steady_clock::now() + 2s;
    while (std::chrono::steady_clock::now() < deadline) {
        device.read(read);
        if (std::ranges::find(read, wanted) != read.end()) {
            return true;
        }
        std::this_thread::sleep_for(5ms);
    }
    return false;
}

void theKernelReadsIt() {
    VirtualPad pad{VirtualPad::Kind::XboxSeriesWireless};
    expect(!pad.node().empty(), "hid-microsoft makes its pad node");
    EvdevDevice gamepad{pad.node()};
    expect(!gamepad.isPad(OwnVirtualPads::Skip), "the shell does not read it as a controller's");
    std::vector<PadEvent> read;
    for (const std::uint16_t key : {BTN_SOUTH, BTN_EAST, BTN_NORTH, BTN_WEST, BTN_TL, BTN_TR,
                                    BTN_SELECT, BTN_START, BTN_MODE, BTN_THUMBL, BTN_THUMBR}) {
        pad.write({{EV_KEY, key, 1}, {EV_SYN, SYN_REPORT, 0}});
        expect(readUntil(gamepad, read, {EV_KEY, key, 1}), "each button is the one pressed");
    }
    const std::optional<fs::path> motionNode = motionBeside(pad.node());
    expect(motionNode.has_value(), "a motion node carries the pad's unique id");
    if (motionNode && ::access(motionNode->c_str(), R_OK) == 0) {
        EvdevDevice motion{*motionNode};
        expect(motion.resolution(ABS_RX) == gyroPerDegree && motion.resolution(ABS_Y) == accelPerG,
               "in the kernel's units");
        std::vector<PadEvent> moved;
        pad.move(Motion{
            .gyro = {gyroPerDegree * 90, 0, 0}, .accel = {0, accelPerG, 0}, .timestampUs = 4000});
        expect(readUntil(motion, moved, {EV_ABS, ABS_RX, gyroPerDegree * 90}) &&
                   readUntil(motion, moved, {EV_ABS, ABS_Y, accelPerG}),
               "the gyro and the accelerometer reach it");
        moved.clear();
        pad.still();
        expect(readUntil(motion, moved, {EV_ABS, ABS_RX, 0}), "held still, it stops turning");
    } else {
        std::printf("wireless_xbox: the motion node is not open to this user\n");
    }
}

void aGameRumblesIt() {
    VirtualPad pad{VirtualPad::Kind::XboxOneWireless, "event99"};
    expect(VirtualPad::servedNode(EvdevDevice{pad.node()}.phys()) == "event99",
           "a service pad names the pad it stands for");
    const int game = ::open(pad.node().c_str(), O_RDWR | O_CLOEXEC);
    expect(game >= 0, "a game opens it");
    ff_effect effect{};
    effect.type = FF_RUMBLE;
    effect.id = -1;
    effect.u.rumble.strong_magnitude = 0xffff;
    effect.replay.length = 1000;
    expect(ioctl(game, EVIOCSFF, &effect) == 0, "and gives it a rumble");
    input_event play{};
    play.type = EV_FF;
    play.code = static_cast<std::uint16_t>(effect.id);
    play.value = 1;
    expect(::write(game, &play, sizeof(play)) == sizeof(play), "which it plays");
    std::optional<Rumble> rumble;
    const auto deadline = std::chrono::steady_clock::now() + 2s;
    while (std::chrono::steady_clock::now() < deadline && !(rumble && rumble->strong > 0xf000)) {
        if (const std::optional<Rumble> now = pad.takeRumble()) {
            rumble = now;
        }
        std::this_thread::sleep_for(5ms);
    }
    expect(rumble && rumble->strong > 0xf000 && rumble->weak == 0, "the strong motor is asked for");
    ::close(game);
}

} // namespace

int main() try {
    theReportsSayWhatIsHeld();
    theOutputReportIsTheMotors();
    idsStayClearOfRealPads();
    if (::access("/dev/uhid", W_OK) != 0) {
        std::printf("wireless_xbox: the kernel's part skipped, /dev/uhid is not writable\n");
        return 0;
    }
    theKernelReadsIt();
    aGameRumblesIt();
    std::printf("wireless_xbox: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
