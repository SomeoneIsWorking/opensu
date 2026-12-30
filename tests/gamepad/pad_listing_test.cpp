// Which virtual pad a game lists first, which is the one player 1 has to play.
#include "pad_listing.hpp"

#include <cstdio>
#include <exception>
#include <filesystem>

#include "check.hpp"
#include "support/test_main.hpp"

using namespace opensu::gamepad;
using opensu::test::expect;
namespace fs = std::filesystem;

namespace {

/// An Ally with two Xbox pads: its own controls' pad made first, one reconnected since.
void aGameListsByJoystickThenEvent() {
    const fs::path classes = fs::path{OPENSU_TEST_SCRATCH} / "pad_listing";
    fs::remove_all(classes);
    fs::create_directories(classes / "event15" / "device" / "js2");
    fs::create_directories(classes / "event9" / "device" / "js7");
    fs::create_directories(classes / "event3" / "device" / "event3");
    const PadListing builtIn = listingOf("/dev/input/event15", classes);
    const PadListing reconnected = listingOf("/dev/input/event9", classes);
    const PadListing plain = listingOf("/dev/input/event3", classes);
    expect(builtIn < reconnected, "the lower joystick is listed first, whatever its event number");
    expect(reconnected < plain, "a pad with no joystick is listed last");
    expect(listingOf("/dev/input/event9", "/nowhere") < listingOf("/dev/input/event15", "/nowhere"),
           "event numbers are compared as numbers");
    fs::remove_all(classes);
}

} // namespace

int main() try {
    aGameListsByJoystickThenEvent();
    std::printf("pad_listing: all checks passed\n");
    return 0;
} catch (const std::exception& error) {
    std::fprintf(stderr, "pad_listing: %s\n", error.what());
    return 1;
}
