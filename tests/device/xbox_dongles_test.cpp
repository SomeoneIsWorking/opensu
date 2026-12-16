// Xbox wireless adapters from a fake /sys/bus/usb/devices as xone lays it out: a working dongle
// with two controllers, one pairing, one without its driver, one suspended, other USB devices
// ignored, a port stuck connecting while xone has no adapter; pairing and disconnecting write the
// attributes.
#include "device/xbox_dongles.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::device::DongleHealth;
using opensu::device::findXboxDongles;
using opensu::device::UsbPlaces;
using opensu::device::XboxDongle;
using opensu::test::expect;

UsbPlaces freshPlaces(const char* name) {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "xbox-dongles" / name;
    fs::remove_all(root);
    fs::create_directories(root / "devices");
    return {.devices = root / "devices", .drivers = root / "drivers"};
}

std::string read(const fs::path& file) {
    std::ifstream in{file};
    std::string line;
    std::getline(in, line);
    return line;
}

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file} << text << "\n";
}

/// A USB device `id` with its first interface, bound to `driver` when it is named.
fs::path usb(const UsbPlaces& places, const std::string& id, const std::string& vendor,
             const std::string& product, const std::string& driver) {
    const fs::path device = places.devices / id;
    write(device / "idVendor", vendor);
    write(device / "idProduct", product);
    write(device / "power" / "runtime_status", "active");
    const fs::path interface = places.devices / (id + ":1.0");
    fs::create_directories(interface);
    if (!driver.empty()) {
        fs::create_symlink("../../../bus/usb/drivers/" + driver, interface / "driver");
    }
    return interface;
}

fs::path dongle(const UsbPlaces& places, const std::string& id) {
    const fs::path interface = usb(places, id, "045e", "02fe", "xone-dongle");
    write(interface / "pairing", "0");
    return interface;
}

void controller(const fs::path& interface, int gip, const std::string& name) {
    const std::string adapter = "gip" + std::to_string(gip);
    write(interface / adapter / "power_off", "");
    write(interface / adapter / (adapter + ".0") / "input" / ("input" + std::to_string(20 + gip)) /
              "name",
          name);
}

void testNone() {
    const UsbPlaces places = freshPlaces("none");
    usb(places, "1-2", "046d", "c548", "usbhid");
    expect(findXboxDongles(places).empty(), "a mouse receiver is no Xbox adapter");
    expect(findXboxDongles({.devices = places.devices / "missing"}).empty(),
           "a machine without USB devices has none");
}

void testWorking() {
    const UsbPlaces places = freshPlaces("working");
    const fs::path interface = dongle(places, "1-4");
    controller(interface, 10, "Microsoft Xbox Controller");
    controller(interface, 2, "Xbox Elite Controller");
    write(interface / "gip3" / "power_off", "");
    const std::vector<XboxDongle> found = findXboxDongles(places);
    expect(found.size() == 1 && found[0].id == "1-4", "the dongle is found by its USB id");
    expect(found[0].health == DongleHealth::Working && found[0].interface == interface,
           "bound to xone and awake, it works");
    expect(!found[0].pairing && found[0].controllable, "it is not pairing, and can be told to");
    expect(found[0].controllers.size() == 3, "each gip adapter is a controller");
    expect(found[0].controllers[0].name == "Xbox Elite Controller" &&
               found[0].controllers[1].name == "Xbox controller" &&
               found[0].controllers[2].name == "Microsoft Xbox Controller",
           "in gip order, named by their input device, a stand-in before it has one");
}

void testPairingAndDisconnect() {
    const UsbPlaces places = freshPlaces("pairing");
    const fs::path interface = dongle(places, "3-1");
    controller(interface, 0, "Microsoft Xbox Controller");
    const XboxDongle found = findXboxDongles(places).at(0);
    expect(setPairing(found, true).empty() && read(interface / "pairing") == "1",
           "Start pairing writes 1");
    expect(findXboxDongles(places).at(0).pairing, "and the dongle reads as pairing");
    expect(setPairing(found, false).empty() && read(interface / "pairing") == "0",
           "Stop pairing writes 0");
    expect(disconnect(found.controllers.at(0)).empty() &&
               read(interface / "gip0" / "power_off") == "1",
           "Disconnect writes 1 to the controller's power_off");
    fs::permissions(interface / "pairing", fs::perms::owner_read);
    expect(!findXboxDongles(places).at(0).controllable,
           "without xone's udev rule it cannot be told to pair");
    expect(!setPairing(found, true).empty(), "and pairing says why it failed");
    fs::permissions(interface / "pairing", fs::perms::owner_read | fs::perms::owner_write);
}

void testNotWorking() {
    const UsbPlaces places = freshPlaces("broken");
    usb(places, "1-5", "045e", "02e6", "");
    const fs::path asleep = dongle(places, "1-6");
    write(places.devices / "1-6" / "power" / "runtime_status", "suspended");
    const std::vector<XboxDongle> found = findXboxDongles(places);
    expect(found.size() == 2 && found[0].health == DongleHealth::NoDriver &&
               found[0].interface.empty() && found[0].controllers.empty(),
           "an old dongle with no driver bound is there but not working");
    expect(!setPairing(found[0], true).empty(), "and cannot pair");
    expect(found[1].health == DongleHealth::Asleep && found[1].interface == asleep,
           "a suspended dongle is not working");
}

void testNotResponding() {
    const UsbPlaces places = freshPlaces("stuck");
    usb(places, "1-2", "046d", "c548", "usbhid");
    write(places.devices / "1-0:1.0" / "usb1-port2" / "state", "configured");
    write(places.devices / "3-0:1.0" / "usb3-port1" / "state", "not attached");
    write(places.devices / "3-0:1.0" / "usb3-port2" / "state", "default");
    write(places.devices / "3-1:1.0" / "3-1-port4" / "state", "addressed");
    expect(findXboxDongles(places).empty(), "without xone loaded, a stuck port is no adapter");
    fs::create_directories(places.drivers / "xone-dongle");
    const std::vector<XboxDongle> found = findXboxDongles(places);
    expect(found.size() == 2 && found[0].id == "3-1.4" && found[1].id == "3-2" &&
               found[0].health == DongleHealth::NotResponding && found[0].interface.empty(),
           "with xone loaded and no adapter, each port stuck connecting is one not responding");
    dongle(places, "1-4");
    expect(findXboxDongles(places).size() == 1 &&
               findXboxDongles(places)[0].health == DongleHealth::Working,
           "a working adapter is listed alone");
}

void testHiddenRun() {
    expect(UsbPlaces::of("/data", true).devices == "/data/hidden-usb" &&
               UsbPlaces::of("/data", true).drivers == "/data/hidden-usb-drivers",
           "a hidden run reads only its own fake devices and drivers");
    expect(UsbPlaces::of("/data", false).devices == "/sys/bus/usb/devices",
           "another run reads the system's");
}

} // namespace

int main() try {
    testNone();
    testWorking();
    testPairingAndDisconnect();
    testNotWorking();
    testNotResponding();
    testHiddenRun();
    std::printf("xbox_dongles: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
