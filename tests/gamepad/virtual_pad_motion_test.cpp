// An Xbox virtual pad with motion: a uinput motion node beside the pad with its unique id, which
// SDL pairs with it, carrying the pad's motion in the kernel's units, and held still at rest. Needs
// a kernel whose uinput sets a unique id (UI_SET_UNIQ, opensu-os's); skipped on another.
#include "evdev_device.hpp"
#include "virtual_pad.hpp"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#include <linux/input-event-codes.h>
#include <unistd.h>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using namespace std::chrono_literals;
using opensu::gamepad::accelPerG;
using opensu::gamepad::EvdevDevice;
using opensu::gamepad::gyroPerDegree;
using opensu::gamepad::Motion;
using opensu::gamepad::PadEvent;
using opensu::gamepad::VirtualPad;
using opensu::test::expect;
namespace fs = std::filesystem;

std::string firstLine(const fs::path& file) {
    std::ifstream in{file};
    std::string line;
    std::getline(in, line);
    return line;
}

/// The motion node beside `pad`: the input device with its uniq and the accelerometer property.
std::optional<fs::path> motionBeside(const fs::path& pad) {
    const fs::path padDevice = fs::path{"/sys/class/input"} / pad.filename() / "device";
    const std::string uniq = firstLine(padDevice / "uniq");
    for (const auto& entry : fs::directory_iterator{"/sys/class/input"}) {
        const fs::path device = entry.path() / "device";
        if (entry.path().filename().string().starts_with("event") &&
            firstLine(device / "uniq") == uniq && entry.path().filename() != pad.filename() &&
            firstLine(device / "properties") == "40") {
            return fs::path{"/dev/input"} / entry.path().filename();
        }
    }
    return std::nullopt;
}

/// Reads `device` into `read`, which keeps what earlier calls read, until it holds `wanted`.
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

void theMotionNodeIsPaired(VirtualPad& pad) {
    expect(pad.hasMotion(), "the pad carries motion");
    const fs::path padDevice = fs::path{"/sys/class/input"} / pad.node().filename() / "device";
    expect(firstLine(padDevice / "uniq") == std::string{VirtualPad::servicePhys} + "event99",
           "the pad's unique id is its phys, which no other pad carries");
    const std::optional<fs::path> motionNode = motionBeside(pad.node());
    expect(motionNode.has_value(), "a motion node carries the pad's unique id");
    if (!motionNode || ::access(motionNode->c_str(), R_OK) != 0) {
        std::printf("virtual_pad_motion: the motion node is not open to this user\n");
        return;
    }
    expect(firstLine(fs::path{"/sys/class/input"} / motionNode->filename() / "device" / "name") ==
               std::string{VirtualPad::serviceName} + std::string{VirtualPad::motionSuffix},
           "named after the pad");
    EvdevDevice motion{*motionNode};
    expect(motion.isMotion(), "the motion node says so");
    expect(!EvdevDevice::openMotion(*motionNode), "the pad service reads it as no controller's");
    expect(motion.resolution(ABS_RX) == gyroPerDegree && motion.resolution(ABS_Y) == accelPerG,
           "in the kernel's units");
    std::vector<PadEvent> read;
    pad.move(Motion{
        .gyro = {gyroPerDegree * 90, 0, 0}, .accel = {0, accelPerG, 0}, .timestampUs = 4000});
    expect(readUntil(motion, read, {EV_ABS, ABS_RX, gyroPerDegree * 90}),
           "the gyro reaches the motion node");
    expect(readUntil(motion, read, {EV_ABS, ABS_Y, accelPerG}), "and the accelerometer");
    expect(readUntil(motion, read, {EV_MSC, MSC_TIMESTAMP, 4000}), "with its time");
    read.clear();
    pad.still();
    expect(readUntil(motion, read, {EV_ABS, ABS_RX, 0}), "held still, it stops turning");
    expect(std::ranges::find(read, PadEvent{EV_ABS, ABS_Y, 0}) == read.end(),
           "and keeps its gravity");
}

} // namespace

int main() try {
    if (::access("/dev/uinput", W_OK) != 0) {
        std::printf("virtual_pad_motion: skipped, /dev/uinput is not writable\n");
        return 0;
    }
    std::optional<VirtualPad> pad;
    try {
        pad.emplace(VirtualPad::Kind::Xbox360, "event99", true);
    } catch (const std::system_error& failure) {
        if (failure.code().value() == ENOTTY || failure.code().value() == EINVAL) {
            std::printf("virtual_pad_motion: skipped, this kernel's uinput sets no unique id\n");
            return 0;
        }
        throw;
    }
    theMotionNodeIsPaired(*pad);
    std::printf("virtual_pad_motion: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
