// A pad whose events overflow the kernel's queue: the reader drops the incomplete stretch and reads
// the pad's state again, so a release lost in the overflow still releases the button.
#include "evdev_device.hpp"
#include "virtual_pad.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <optional>
#include <thread>
#include <vector>

#include <linux/input-event-codes.h>
#include <unistd.h>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using namespace std::chrono_literals;
using opensu::gamepad::EvdevDevice;
using opensu::gamepad::PadEvent;
using opensu::gamepad::VirtualPad;
using opensu::test::expect;

/// The button's last value in `events`, or nothing when they never name it.
std::optional<int> lastValue(const std::vector<PadEvent>& events, std::uint16_t key) {
    const auto found =
        std::ranges::find_if(events.rbegin(), events.rend(), [key](const PadEvent& e) {
            return e.type == EV_KEY && e.code == key;
        });
    return found == events.rend() ? std::nullopt : std::optional<int>{found->value};
}

void aLostReleaseStillReleases(VirtualPad& pad) {
    if (::access(pad.node().c_str(), R_OK) != 0) {
        std::printf("evdev_resync: the pad's node is not open to this user\n");
        return;
    }
    EvdevDevice device{pad.node()};
    std::vector<PadEvent> read;
    pad.write({{EV_KEY, BTN_SOUTH, 1}, {EV_SYN, SYN_REPORT, 0}});
    std::this_thread::sleep_for(50ms);
    device.read(read);
    expect(lastValue(read, BTN_SOUTH) == 1, "the press is read");
    // Far more reports than the reader's queue holds, unread, with the release among the first.
    pad.write({{EV_KEY, BTN_SOUTH, 0}, {EV_SYN, SYN_REPORT, 0}});
    for (int i = 0; i < 4000; ++i) {
        pad.write({{EV_ABS, ABS_X, (i % 2) * 1000}, {EV_SYN, SYN_REPORT, 0}});
    }
    std::this_thread::sleep_for(50ms);
    read.clear();
    device.read(read);
    expect(std::ranges::none_of(read,
                                [](const PadEvent& e) {
                                    return e.type == EV_SYN && e.code == SYN_DROPPED;
                                }),
           "the overflow itself is not passed on");
    expect(lastValue(read, BTN_SOUTH) == 0, "the button ends released though its release was lost");
}

} // namespace

int main() try {
    if (::access("/dev/uinput", W_OK) != 0) {
        std::printf("evdev_resync: skipped, /dev/uinput is not writable\n");
        return 0;
    }
    VirtualPad pad{VirtualPad::Kind::Xbox360, "event98", false};
    aLostReleaseStillReleases(pad);
    std::printf("evdev_resync: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
