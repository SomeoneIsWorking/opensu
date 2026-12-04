#include "virtual_pad.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <random>
#include <string>
#include <system_error>
#include <thread>

#include <fcntl.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "lucent/log.h"
#include "sdl_guid.hpp"
#include "uhid_device.hpp"
#include "uinput_write.hpp"

namespace paintedwall::gamepad {
namespace {

void check(int result, const char* what) {
    if (result < 0) {
        throw std::system_error{errno, std::generic_category(), what};
    }
}

/// xpad's Xbox 360 keys.
constexpr int keys[] = {BTN_SOUTH,  BTN_EAST,  BTN_NORTH, BTN_WEST,   BTN_TL,    BTN_TR,
                        BTN_SELECT, BTN_START, BTN_MODE,  BTN_THUMBL, BTN_THUMBR};

struct Axis {
    int code;
    AxisRange range;
    int fuzz;
    int flat;
};

/// xpad's Xbox 360 axes.
constexpr Axis axes[] = {
    {ABS_X, virtualStick, 16, 128},  {ABS_Y, virtualStick, 16, 128},
    {ABS_RX, virtualStick, 16, 128}, {ABS_RY, virtualStick, 16, 128},
    {ABS_Z, virtualTrigger, 0, 0},   {ABS_RZ, virtualTrigger, 0, 0},
    {ABS_HAT0X, {-1, 1}, 0, 0},      {ABS_HAT0Y, {-1, 1}, 0, 0},
};

constexpr std::uint16_t sony = 0x054c;
constexpr VirtualPad::UsbId dualShock4V1{sony, 0x05c4};
constexpr VirtualPad::UsbId dualShock4V2{sony, 0x09cc};
/// A USB DualShock 4's; with hid-playstation's 0x8000 it is the version SDL maps by position.
constexpr std::uint32_t dualShock4Version = 0x0111;

/// The first line of a sysfs file, or empty.
std::string firstLine(const std::filesystem::path& file) {
    std::ifstream in{file};
    std::string line;
    std::getline(in, line);
    return line;
}

/// A locally administered address, made fresh so no two pads share one.
DualShock4Report::Mac freshMac() {
    std::random_device random;
    DualShock4Report::Mac mac{};
    for (std::uint8_t& octet : mac) {
        octet = static_cast<std::uint8_t>(random());
    }
    // hid-playstation prints the last octet first; its low bits mark a local, unicast address.
    mac[5] = static_cast<std::uint8_t>((mac[5] & 0xfcU) | 0x02U);
    return mac;
}

/// `mac` as hid-playstation writes it into the devices' uniq.
std::string uniqOf(const DualShock4Report::Mac& mac) {
    return std::format("{:02x}:{:02x}:{:02x}:{:02x}:{:02x}:{:02x}", mac[5], mac[4], mac[3], mac[2],
                       mac[1], mac[0]);
}

} // namespace

bool VirtualPad::isOwn(std::string_view deviceName, std::string_view devicePhys) {
    return devicePhys == phys || deviceName.starts_with(dualShock4Name);
}

VirtualPad::UsbId VirtualPad::idOf(Kind kind) {
    switch (kind) {
    case Kind::DualShock4:
        return dualShock4V1;
    case Kind::DualShock4V2:
        return dualShock4V2;
    case Kind::Xbox360:
        break;
    }
    return {vendor, product};
}

std::optional<VirtualPad::Kind> VirtualPad::dualShock4Beside(const std::vector<UsbId>& connected) {
    for (const Kind kind : {Kind::DualShock4, Kind::DualShock4V2}) {
        if (std::ranges::find(connected, idOf(kind)) == connected.end()) {
            return kind;
        }
    }
    return std::nullopt;
}

PadCapabilities VirtualPad::capabilities() {
    PadCapabilities out;
    for (const int key : keys) {
        out.keys.insert(static_cast<std::uint16_t>(key));
    }
    for (const Axis& axis : axes) {
        out.axes[static_cast<std::uint16_t>(axis.code)] = axis.range;
    }
    return out;
}

static_assert(VirtualPad::bus == BUS_USB);

std::string VirtualPad::sdlGuid() {
    return gamepad::sdlGuid(
        {.bus = bus, .vendor = vendor, .product = product, .version = version, .name = name});
}

VirtualPad::VirtualPad(Kind kind) : kind_{kind} {
    if (kind == Kind::Xbox360) {
        makeXbox360();
    } else {
        makeDualShock4();
    }
}

void VirtualPad::makeDualShock4() {
    const DualShock4Report::Mac mac = freshMac();
    UhidDevice::Features features;
    for (const std::uint8_t id : {0x02, 0x12, 0xa3}) {
        features[id] = DualShock4Report::feature(id, mac);
    }
    const UsbId id = idOf(kind_);
    uhid_ = std::make_unique<UhidDevice>(UhidDevice::Identity{.name = std::string{dualShock4Name},
                                                              .phys = std::string{phys},
                                                              .bus = bus,
                                                              .vendor = id.vendor,
                                                              .product = id.product,
                                                              .version = dualShock4Version},
                                         DualShock4Report::descriptor(), std::move(features));
    // hid-playstation reads the first report as where everything stands.
    uhid_->input(report_.input());
    awaitDualShock4(uniqOf(mac));
}

void VirtualPad::awaitDualShock4(const std::string& uniq) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{2};
    while (std::chrono::steady_clock::now() < deadline) {
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator{"/sys/class/input", error}) {
            const std::string name = entry.path().filename().string();
            const std::filesystem::path device = entry.path() / "device";
            if (!name.starts_with("event") || firstLine(device / "uniq") != uniq ||
                firstLine(device / "properties") != "0") {
                continue;
            }
            node_ = std::filesystem::path{"/dev/input"} / name;
            if (::access(node_.c_str(), R_OK) == 0) {
                lucent::info("gamepad", "{} is {} ({})", dualShock4Name, node_.string(), uniq);
                return;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    lucent::warn("gamepad", "{} ({}) has no pad node open to this user; a game may not see it",
                 dualShock4Name, uniq);
}

void VirtualPad::makeXbox360() {
    fd_ = ::open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    check(fd_, "open /dev/uinput");
    try {
        check(ioctl(fd_, UI_SET_EVBIT, EV_KEY), "UI_SET_EVBIT EV_KEY");
        check(ioctl(fd_, UI_SET_EVBIT, EV_ABS), "UI_SET_EVBIT EV_ABS");
        for (const int key : keys) {
            check(ioctl(fd_, UI_SET_KEYBIT, key), "UI_SET_KEYBIT");
        }
        for (const Axis& axis : axes) {
            check(ioctl(fd_, UI_SET_ABSBIT, axis.code), "UI_SET_ABSBIT");
            uinput_abs_setup setup{};
            setup.code = static_cast<std::uint16_t>(axis.code);
            setup.absinfo.minimum = axis.range.min;
            setup.absinfo.maximum = axis.range.max;
            setup.absinfo.fuzz = axis.fuzz;
            setup.absinfo.flat = axis.flat;
            check(ioctl(fd_, UI_ABS_SETUP, &setup), "UI_ABS_SETUP");
        }
        check(ioctl(fd_, UI_SET_PHYS, std::string{phys}.c_str()), "UI_SET_PHYS");
        uinput_setup setup{};
        setup.id.bustype = bus;
        setup.id.vendor = vendor;
        setup.id.product = product;
        setup.id.version = version;
        std::copy_n(name.begin(), std::min(name.size(), sizeof(setup.name) - 1), setup.name);
        check(ioctl(fd_, UI_DEV_SETUP, &setup), "UI_DEV_SETUP");
        check(ioctl(fd_, UI_DEV_CREATE), "UI_DEV_CREATE");
    } catch (...) {
        ::close(fd_);
        throw;
    }
    awaitAccess();
}

void VirtualPad::awaitAccess() {
    std::array<char, 64> sysname{};
    if (ioctl(fd_, UI_GET_SYSNAME(sysname.size()), sysname.data()) < 0) {
        return;
    }
    const std::filesystem::path device =
        std::filesystem::path{"/sys/devices/virtual/input"} / sysname.data();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{2};
    while (std::chrono::steady_clock::now() < deadline) {
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator{device, error}) {
            const std::string name = entry.path().filename().string();
            if (!name.starts_with("event")) {
                continue;
            }
            node_ = std::filesystem::path{"/dev/input"} / name;
            if (::access(node_.c_str(), R_OK | W_OK) == 0) {
                return;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    lucent::warn("gamepad", "{} is not yet open to this user; a game may not see it",
                 sysname.data());
}

VirtualPad::~VirtualPad() {
    if (fd_ >= 0) {
        ioctl(fd_, UI_DEV_DESTROY);
        ::close(fd_);
    }
}

void VirtualPad::write(const std::vector<PadEvent>& events) {
    if (!uhid_) {
        writeUinput(fd_, events);
        return;
    }
    for (const PadEvent& event : events) {
        if (report_.apply(event)) {
            uhid_->input(report_.input());
        }
    }
}

void VirtualPad::move(const Motion& motion) {
    if (!uhid_) {
        return;
    }
    report_.setMotion(motion);
    uhid_->input(report_.input());
}

} // namespace paintedwall::gamepad
