// xbox_dongles — Xbox wireless adapters (USB 045e:02e6, 02fe, 02f9, 091e) and the controllers
// connected through them, from sysfs as the xone driver exposes them: `pairing` and one `gip<N>`
// adapter per controller on the dongle's interface, `power_off` on each. xone's udev rule makes
// those writable by the signed-in user.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace opensu::device {

/// Where the USB devices are read from.
struct UsbPlaces {
    /// The USB devices and their interfaces, each a sysfs folder.
    std::filesystem::path devices{"/sys/bus/usb/devices"};
    /// The USB drivers registered, each a folder.
    std::filesystem::path drivers{"/sys/bus/usb/drivers"};

    /// The system's, or in a hidden run only `<dataDir>/hidden-usb` and `hidden-usb-drivers`,
    /// which nothing is unless a maintainer tool puts a fake there.
    [[nodiscard]] static UsbPlaces of(const std::filesystem::path& dataDir, bool hidden) {
        if (!hidden) {
            return {};
        }
        return {.devices = dataDir / "hidden-usb", .drivers = dataDir / "hidden-usb-drivers"};
    }
};

/// A controller connected through a dongle.
struct XboxController {
    /// Its `gip<N>` adapter folder, which takes `power_off`.
    std::filesystem::path adapter;
    /// Its input device's name.
    std::string name;

    bool operator==(const XboxController&) const = default;
};

/// Whether a dongle works.
enum class DongleHealth : std::uint8_t {
    Working,
    /// No interface of it is bound to xone-dongle.
    NoDriver,
    /// The USB device is suspended; xone keeps it awake, so it stopped answering.
    Asleep,
    /// Not enumerated: xone is loaded with no adapter, and a USB port holds a device that never
    /// finished connecting, as an adapter whose firmware hung across sleep does.
    NotResponding,
};

/// One Xbox wireless adapter.
struct XboxDongle {
    /// Its USB device's name in sysfs, such as `1-4`; for `NotResponding`, the name its port's
    /// device would take.
    std::string id;
    DongleHealth health{DongleHealth::Working};
    /// Its interface bound to xone-dongle; empty with no driver.
    std::filesystem::path interface;
    /// Whether it is pairing now.
    bool pairing{false};
    /// Whether this user can write `pairing`, which xone's udev rule allows.
    bool controllable{false};
    /// The controllers connected through it, in `gip` order.
    std::vector<XboxController> controllers;

    bool operator==(const XboxDongle&) const = default;
};

/// The dongles `places` show, in USB order, or with xone loaded and none, each port stuck
/// connecting as `NotResponding`; none off Linux (`xbox_dongles_none.cpp`).
[[nodiscard]] std::vector<XboxDongle> findXboxDongles(const UsbPlaces& places);

/// Starts or stops `dongle`'s pairing; pairing ends by itself after 60 s or when a controller
/// joins. Returns why it failed, or empty.
[[nodiscard]] std::string setPairing(const XboxDongle& dongle, bool on);

/// Turns `controller` off, which disconnects it. Returns why it failed, or empty.
[[nodiscard]] std::string disconnect(const XboxController& controller);

} // namespace opensu::device
