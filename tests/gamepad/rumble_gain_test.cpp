// The rumble gain: a percent as FF_GAIN's value, and the one input event written to the pad's node.
#include "rumble_gain.hpp"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include <linux/input.h>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu::gamepad;
using opensu::test::expect;

void percentIsTheGain() {
    expect(rumbleGain(100) == 0xffff && rumbleGain(0) == 0 && rumbleGain(50) == 0x7fff,
           "a percent of FF_GAIN's full 0xffff");
    expect(rumbleGain(150) == 0xffff && rumbleGain(-5) == 0, "kept within 0 to 100");
}

void gainIsThePercent() {
    expect(rumblePercent(0xffff) == 100 && rumblePercent(0) == 0 && rumblePercent(0x7fff) == 50,
           "FF_GAIN back to a percent");
    for (const int percent : {0, 1, 33, 50, 99, 100}) {
        expect(rumblePercent(rumbleGain(percent)) == percent, "a percent survives the round trip");
    }
}

void oneEventIsWritten() {
    const fs::path node = fs::path{OPENSU_TEST_SCRATCH} / "rumble-gain" / "event9";
    fs::create_directories(node.parent_path());
    std::ofstream{node}.close();
    expect(writeRumbleGain(node, 40).empty(), "the node takes it");
    std::ifstream in{node, std::ios::binary};
    const std::string bytes{std::istreambuf_iterator<char>{in}, {}};
    input_event event{};
    expect(bytes.size() == sizeof(event), "one input event");
    std::memcpy(&event, bytes.data(), sizeof(event));
    expect(event.type == EV_FF && event.code == FF_GAIN && event.value == rumbleGain(40),
           "EV_FF FF_GAIN at 40%");
    expect(!writeRumbleGain(node.parent_path() / "missing", 40).empty(),
           "a node that is not there says why");
}

} // namespace

int main() try {
    percentIsTheGain();
    gainIsThePercent();
    oneEventIsWritten();
    std::puts("rumble_gain: all checks passed");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
