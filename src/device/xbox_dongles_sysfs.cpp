#include "xbox_dongles.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include <unistd.h>

namespace opensu::device {
namespace {

namespace fs = std::filesystem;

// xone's dongle table: old, new, and the ones built into ASUS, Lenovo and Surface Book 2 machines.
constexpr std::string_view microsoft = "045e";
constexpr std::array<std::string_view, 4> dongleProducts{"02e6", "02fe", "02f9", "091e"};
constexpr std::string_view dongleDriver = "xone-dongle";
// A hub port's device state while it is connected but not yet configured.
constexpr std::array<std::string_view, 2> connectingStates{"default", "addressed"};
constexpr std::string_view portInfix = "-port";

std::string firstLine(const fs::path& file) {
    std::ifstream in{file};
    std::string line;
    std::getline(in, line);
    return line;
}

bool isDongle(const fs::path& device) {
    return firstLine(device / "idVendor") == microsoft &&
           std::ranges::find(dongleProducts, firstLine(device / "idProduct")) !=
               dongleProducts.end();
}

/// The name of `gip`'s first input device, or a stand-in while it has none.
std::string controllerName(const fs::path& gip) {
    std::error_code failed;
    const fs::path inputs = gip / (gip.filename().string() + ".0") / "input";
    for (const fs::directory_entry& input : fs::directory_iterator{inputs, failed}) {
        if (std::string name = firstLine(input.path() / "name"); !name.empty()) {
            return name;
        }
    }
    return "Xbox controller";
}

std::vector<XboxController> controllersOn(const fs::path& interface) {
    std::vector<XboxController> found;
    std::error_code failed;
    for (const fs::directory_entry& entry : fs::directory_iterator{interface, failed}) {
        const std::string name = entry.path().filename().string();
        if (name.starts_with("gip") && name.find('.') == std::string::npos) {
            found.push_back({.adapter = entry.path(), .name = controllerName(entry.path())});
        }
    }
    std::ranges::sort(found, [](const XboxController& one, const XboxController& other) {
        const std::string a = one.adapter.filename().string();
        const std::string b = other.adapter.filename().string();
        return a.size() != b.size() ? a.size() < b.size() : a < b;
    });
    return found;
}

/// The interface of `device` (named `id`) bound to xone-dongle, or empty.
fs::path boundInterface(const fs::path& devices, const std::string& id) {
    std::error_code failed;
    for (const fs::directory_entry& entry : fs::directory_iterator{devices, failed}) {
        const std::string name = entry.path().filename().string();
        if (!name.starts_with(id + ":")) {
            continue;
        }
        std::error_code unlinked;
        const fs::path driver = fs::read_symlink(entry.path() / "driver", unlinked);
        if (!unlinked && driver.filename() == dongleDriver) {
            return entry.path();
        }
    }
    return {};
}

/// The device name a hub port's device takes: `usb3-port2` gives `3-2`, `3-1-port4` gives `3-1.4`.
std::string portDeviceName(const std::string& port) {
    const std::size_t infix = port.rfind(portInfix);
    const std::string hub = port.substr(0, infix);
    const std::string number = port.substr(infix + portInfix.size());
    if (hub.starts_with("usb")) {
        return hub.substr(3) + "-" + number;
    }
    return hub + "." + number;
}

/// The device names of the ports on every hub whose device is connected but not configured.
std::vector<std::string> connectingPorts(const fs::path& devices) {
    std::vector<std::string> found;
    std::error_code failed;
    for (const fs::directory_entry& interface : fs::directory_iterator{devices, failed}) {
        if (interface.path().filename().string().find(':') == std::string::npos) {
            continue;
        }
        std::error_code unreadable;
        for (const fs::directory_entry& port :
             fs::directory_iterator{interface.path(), unreadable}) {
            const std::string name = port.path().filename().string();
            if (name.find(portInfix) == std::string::npos) {
                continue;
            }
            if (std::ranges::find(connectingStates, firstLine(port.path() / "state")) !=
                connectingStates.end()) {
                found.push_back(portDeviceName(name));
            }
        }
    }
    return found;
}

} // namespace

std::vector<XboxDongle> findXboxDongles(const UsbPlaces& places) {
    std::vector<XboxDongle> found;
    std::error_code failed;
    for (const fs::directory_entry& entry : fs::directory_iterator{places.devices, failed}) {
        const std::string id = entry.path().filename().string();
        if (id.find(':') != std::string::npos || !isDongle(entry.path())) {
            continue;
        }
        XboxDongle dongle;
        dongle.id = id;
        dongle.interface = boundInterface(places.devices, id);
        if (dongle.interface.empty()) {
            dongle.health = DongleHealth::NoDriver;
        } else if (firstLine(entry.path() / "power" / "runtime_status") == "suspended") {
            dongle.health = DongleHealth::Asleep;
        }
        if (!dongle.interface.empty()) {
            const fs::path pairing = dongle.interface / "pairing";
            dongle.pairing = firstLine(pairing) == "1";
            dongle.controllable = ::access(pairing.c_str(), W_OK) == 0;
            dongle.controllers = controllersOn(dongle.interface);
        }
        found.push_back(std::move(dongle));
    }
    std::error_code unreadable;
    if (found.empty() && fs::exists(places.drivers / dongleDriver, unreadable)) {
        for (std::string& port : connectingPorts(places.devices)) {
            XboxDongle stuck;
            stuck.id = std::move(port);
            stuck.health = DongleHealth::NotResponding;
            found.push_back(std::move(stuck));
        }
    }
    std::ranges::sort(found, {}, &XboxDongle::id);
    return found;
}

} // namespace opensu::device
