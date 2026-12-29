// A hidden run's game is shown no real pad: the ids of the system's input devices, from a sysfs of
// the test's own, and what `EvdevPads` tells a game when they take some or all of a virtual pad's.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "evdev_device.hpp"
#include "evdev_pads.hpp"
#include "foreign_pads.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu::gamepad;
using opensu::test::expect;
using UsbId = VirtualPad::UsbId;

void addDevice(const fs::path& inputClass, const std::string& node, const std::string& vendor,
               const std::string& product, const std::string& phys) {
    const fs::path device = inputClass / node / "device";
    fs::create_directories(device / "id");
    std::ofstream{device / "id" / "vendor"} << vendor << "\n";
    std::ofstream{device / "id" / "product"} << product << "\n";
    std::ofstream{device / "phys"} << phys << "\n";
}

/// What a game of a hidden run beside pads of `foreign` ids is told.
std::vector<std::string> told(const fs::path& inputs, std::vector<UsbId> foreign) {
    EvdevPads pads{inputs,           std::nullopt, OwnVirtualPads::Skip,
                   PadReader::Shell, {},           std::move(foreign)};
    return pads.hold({}, WiiRemoteHold::AsPads, KeptPads::Unseen, PadShown::Xbox).environment;
}

bool keepsTo(const std::vector<std::string>& environment, const std::string& ids) {
    return std::ranges::find(environment, "SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=" + ids) !=
           environment.end();
}

} // namespace

int main() try {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "foreign-pads";
    fs::remove_all(root);
    const fs::path inputClass = root / "class";
    addDevice(inputClass, "event15", "045e", "028e", "opensu/pads/event6");
    addDevice(inputClass, "event16", "045e", "028e", "opensu/pads/event6");
    addDevice(inputClass, "event17", "045e", "0b12", "opensu/virtual-pad");
    addDevice(inputClass, "event18", "045e", "02ea",
              std::string{EvdevDevice::leftAlonePhys} + "/game-run");
    addDevice(inputClass, "js2", "054c", "0ce6", "");
    const std::vector<UsbId> ids = foreignUsbIds(inputClass);
    expect(ids.size() == 2 && std::ranges::find(ids, UsbId{0x045e, 0x028e}) != ids.end() &&
               std::ranges::find(ids, UsbId{0x045e, 0x0b12}) != ids.end(),
           "the system's devices, once each, without the pad a run made for its game");
    expect(foreignUsbIds(root / "none").empty(), "none where there is no such directory");

    const fs::path inputs = root / "inputs";
    fs::create_directories(inputs);
    const std::vector<std::string> beside = told(inputs, ids);
    expect(std::ranges::none_of(beside,
                                [](const std::string& entry) {
                                    return entry.find("0x028e") != std::string::npos ||
                                           entry.find("0x0b12") != std::string::npos;
                                }) &&
               !beside.empty(),
           "a game is kept to an id no real pad has");
    expect(keepsTo(told(inputs, {UsbId{0x045e, 0x028e}, VirtualPad::idOf(VirtualPad::Kind::XboxOne),
                                 VirtualPad::idOf(VirtualPad::Kind::XboxSeries),
                                 VirtualPad::idOf(VirtualPad::Kind::XboxSeriesWireless),
                                 VirtualPad::idOf(VirtualPad::Kind::XboxOneWireless)}),
                   "0x0000/0x0000"),
           "with every id taken it is shown no pad");
    std::printf("foreign_pads: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
