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
#include <span>
#include <string>
#include <system_error>
#include <thread>
#include <utility>

#include <fcntl.h>
#include <linux/uinput.h>
#include <sys/eventfd.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "lucent/log.h"
#include "rumble_gain.hpp"
#include "sdl_guid.hpp"
#include "uhid_device.hpp"
#include "uinput_write.hpp"

// opensu-os's kernel (SomeoneIsWorking/linux 595bbc0b3); the system's headers may predate it.
#ifndef UI_SET_UNIQ
#define UI_SET_UNIQ _IOW(UINPUT_IOCTL_BASE, 111, char*)
#endif

namespace opensu::gamepad {
namespace {

void check(int result, const char* what) {
    if (result < 0) {
        throw std::system_error{errno, std::generic_category(), what};
    }
}

/// xpad's Xbox 360 keys.
constexpr int keys[] = {BTN_SOUTH,  BTN_EAST,  BTN_NORTH, BTN_WEST,   BTN_TL,    BTN_TR,
                        BTN_SELECT, BTN_START, BTN_MODE,  BTN_THUMBL, BTN_THUMBR};

/// xpad's Elite paddles, which a service pad carries for the pads with back buttons.
constexpr int paddles[] = {BTN_TRIGGER_HAPPY5, BTN_TRIGGER_HAPPY6, BTN_TRIGGER_HAPPY7,
                           BTN_TRIGGER_HAPPY8};

/// How many effects a game may upload at once.
constexpr std::uint32_t effectsMax = 16;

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

/// The motion node's axes, as hid-playstation's: accelerometer at `accelPerG` a g to 4 g, gyro at
/// `gyroPerDegree` a degree a second to 2000.
constexpr std::int32_t accelRange = 4 * accelPerG;
constexpr std::int32_t gyroRange = 2000 * gyroPerDegree;

constexpr std::uint16_t microsoft = 0x045e;
constexpr VirtualPad::UsbId xbox360{microsoft, 0x028e};
constexpr VirtualPad::UsbId xboxOne{microsoft, 0x02ea};
constexpr VirtualPad::UsbId xboxSeries{microsoft, 0x0b12};
/// Bluetooth ids hid-microsoft binds; 0x02fd it reads without its Back button.
constexpr VirtualPad::UsbId xboxSeriesWireless{microsoft, 0x0b13};
constexpr VirtualPad::UsbId xboxOneWireless{microsoft, 0x0b20};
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

/// `mac` as a Bluetooth pad's uniq has it.
std::string uniqOf(const DualShock4Report::Mac& mac) {
    return std::format("{:02x}:{:02x}:{:02x}:{:02x}:{:02x}:{:02x}", mac[5], mac[4], mac[3], mac[2],
                       mac[1], mac[0]);
}

} // namespace

bool VirtualPad::isOwn(std::string_view deviceName, std::string_view devicePhys) {
    return devicePhys == phys || deviceName.starts_with(dualShock4Name);
}

std::string_view VirtualPad::servedNode(std::string_view devicePhys) {
    if (!devicePhys.starts_with(servicePhys)) {
        return {};
    }
    return devicePhys.substr(servicePhys.size());
}

VirtualPad::UsbId VirtualPad::idOf(Kind kind) {
    switch (kind) {
    case Kind::DualShock4:
        return dualShock4V1;
    case Kind::DualShock4V2:
        return dualShock4V2;
    case Kind::XboxOne:
        return xboxOne;
    case Kind::XboxSeries:
        return xboxSeries;
    case Kind::XboxSeriesWireless:
        return xboxSeriesWireless;
    case Kind::XboxOneWireless:
        return xboxOneWireless;
    case Kind::Xbox360:
        break;
    }
    return xbox360;
}

bool VirtualPad::isXbox(Kind kind) noexcept {
    return kind != Kind::DualShock4 && kind != Kind::DualShock4V2;
}

bool VirtualPad::isWireless(Kind kind) noexcept {
    return kind == Kind::XboxSeriesWireless || kind == Kind::XboxOneWireless;
}

std::optional<VirtualPad::Kind> VirtualPad::xboxBeside(const std::vector<UsbId>& connected) {
    for (const Kind kind : {Kind::Xbox360, Kind::XboxOne, Kind::XboxSeries}) {
        if (std::ranges::find(connected, idOf(kind)) == connected.end()) {
            return kind;
        }
    }
    return std::nullopt;
}

std::optional<VirtualPad::Kind> VirtualPad::keptBeside(const std::vector<UsbId>& connected) {
    const std::optional<Kind> made = xboxBeside(connected);
    for (const Kind kind : {Kind::XboxSeries, Kind::XboxOne, Kind::Xbox360}) {
        if (kind != made && std::ranges::find(connected, idOf(kind)) == connected.end()) {
            return kind;
        }
    }
    return std::nullopt;
}

std::optional<VirtualPad::Kind> VirtualPad::dualShock4Beside(const std::vector<UsbId>& connected) {
    for (const Kind kind : {Kind::DualShock4, Kind::DualShock4V2}) {
        if (std::ranges::find(connected, idOf(kind)) == connected.end()) {
            return kind;
        }
    }
    return std::nullopt;
}

std::optional<VirtualPad::Kind>
VirtualPad::wirelessXboxBeside(const std::vector<UsbId>& connected) {
    for (const Kind kind : {Kind::XboxSeriesWireless, Kind::XboxOneWireless}) {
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
static_assert(VirtualPad::wirelessBus == BUS_BLUETOOTH);

std::string VirtualPad::sdlGuid(Kind kind) {
    const UsbId id = idOf(kind);
    const bool wireless = isWireless(kind);
    return gamepad::sdlGuid({.bus = wireless ? wirelessBus : bus,
                             .vendor = id.vendor,
                             .product = id.product,
                             .version = wireless ? wirelessVersion : version,
                             .name = name});
}

VirtualPad::VirtualPad(Kind kind, std::string_view serves, bool motion)
    : kind_{kind}, serves_{serves} {
    if (isWireless(kind)) {
        makeWirelessXbox();
    } else if (isXbox(kind)) {
        makeXbox(motion);
    } else {
        makeDualShock4();
    }
}

std::string VirtualPad::identity() const {
    return serves_.empty() ? std::string{phys} : std::string{servicePhys} + serves_;
}

void VirtualPad::makeWirelessXbox() {
    const std::string uniq = uniqOf(freshMac());
    const std::string shown{serves_.empty() ? name : serviceName};
    const UsbId id = idOf(kind_);
    reportedWake_ = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    check(reportedWake_, "eventfd");
    // First, so its node is there when a program finds the pad's. Under the pad's own id its
    // driver would take it for a second pad.
    uhidMotion_ =
        std::make_unique<UhidDevice>(UhidDevice::Identity{.name = shown + std::string{motionSuffix},
                                                          .phys = identity(),
                                                          .uniq = uniq,
                                                          .bus = bus,
                                                          .vendor = 0,
                                                          .product = 0,
                                                          .version = 0},
                                     XboxReport::motionDescriptor(), UhidDevice::Features{},
                                     [](std::span<const std::uint8_t> /*output*/) {
                                     });
    uhid_ = std::make_unique<UhidDevice>(UhidDevice::Identity{.name = shown,
                                                              .phys = identity(),
                                                              .uniq = uniq,
                                                              .bus = wirelessBus,
                                                              .vendor = id.vendor,
                                                              .product = id.product,
                                                              .version = wirelessVersion},
                                         XboxReport::descriptor(), UhidDevice::Features{},
                                         [this](std::span<const std::uint8_t> output) {
                                             reported(output);
                                         });
    awaitDriver(uniq);
    // The sticks' centre is not the range's low end, which an unread axis reads as.
    uhid_->input(xboxReport_.input());
}

void VirtualPad::makeDualShock4() {
    const DualShock4Report::Mac mac = freshMac();
    UhidDevice::Features features;
    for (const std::uint8_t id : {0x02, 0x12, 0xa3}) {
        features[id] = DualShock4Report::feature(id, mac);
    }
    const UsbId id = idOf(kind_);
    reportedWake_ = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    check(reportedWake_, "eventfd");
    const bool service = !serves_.empty();
    uhid_ = std::make_unique<UhidDevice>(
        UhidDevice::Identity{.name = std::string{service ? serviceDualShock4Name : dualShock4Name},
                             .phys = identity(),
                             .bus = bus,
                             .vendor = id.vendor,
                             .product = id.product,
                             .version = dualShock4Version},
        DualShock4Report::descriptor(), std::move(features),
        [this](std::span<const std::uint8_t> output) {
            reported(output);
        });
    // hid-playstation reads the first report as where everything stands.
    uhid_->input(report_.input());
    awaitDriver(uniqOf(mac));
}

void VirtualPad::awaitDriver(const std::string& uniq) {
    const std::string product = std::format("{:04x}", idOf(kind_).product);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{2};
    while (std::chrono::steady_clock::now() < deadline) {
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator{"/sys/class/input", error}) {
            const std::string name = entry.path().filename().string();
            const std::filesystem::path device = entry.path() / "device";
            if (!name.starts_with("event") || firstLine(device / "uniq") != uniq ||
                firstLine(device / "id/product") != product ||
                firstLine(device / "properties") != "0") {
                continue;
            }
            node_ = std::filesystem::path{"/dev/input"} / name;
            if (::access(node_.c_str(), R_OK) == 0) {
                lucent::info("gamepad", "the virtual pad {} is {} ({})", product, node_.string(),
                             uniq);
                return;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    lucent::warn("gamepad",
                 "the virtual pad {} ({}) has no node open to this user; a game may not see it",
                 product, uniq);
}

void VirtualPad::makeXbox(bool motion) {
    fd_ = ::open("/dev/uinput", O_RDWR | O_NONBLOCK | O_CLOEXEC);
    check(fd_, "open /dev/uinput");
    try {
        check(ioctl(fd_, UI_SET_EVBIT, EV_KEY), "UI_SET_EVBIT EV_KEY");
        check(ioctl(fd_, UI_SET_EVBIT, EV_ABS), "UI_SET_EVBIT EV_ABS");
        check(ioctl(fd_, UI_SET_EVBIT, EV_FF), "UI_SET_EVBIT EV_FF");
        check(ioctl(fd_, UI_SET_FFBIT, FF_RUMBLE), "UI_SET_FFBIT FF_RUMBLE");
        if (!serves_.empty()) {
            // Programs, the shell among them, set the strength the service plays at.
            check(ioctl(fd_, UI_SET_FFBIT, FF_GAIN), "UI_SET_FFBIT FF_GAIN");
        }
        for (const int key : keys) {
            check(ioctl(fd_, UI_SET_KEYBIT, key), "UI_SET_KEYBIT");
        }
        if (!serves_.empty()) {
            for (const int key : paddles) {
                check(ioctl(fd_, UI_SET_KEYBIT, key), "UI_SET_KEYBIT");
            }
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
        const std::string identity = this->identity();
        check(ioctl(fd_, UI_SET_PHYS, identity.c_str()), "UI_SET_PHYS");
        // The id SDL pairs the motion node by, which no other pad carries.
        const std::string uniq = uniqOf(freshMac());
        if (motion) {
            check(ioctl(fd_, UI_SET_UNIQ, uniq.c_str()), "UI_SET_UNIQ");
        }
        const UsbId id = idOf(kind_);
        uinput_setup setup{};
        setup.id.bustype = bus;
        setup.id.vendor = id.vendor;
        setup.id.product = id.product;
        setup.id.version = version;
        setup.ff_effects_max = effectsMax;
        const std::string_view shown = serves_.empty() ? name : serviceName;
        std::copy_n(shown.begin(), std::min(shown.size(), sizeof(setup.name) - 1), setup.name);
        check(ioctl(fd_, UI_DEV_SETUP, &setup), "UI_DEV_SETUP");
        check(ioctl(fd_, UI_DEV_CREATE), "UI_DEV_CREATE");
        if (motion) {
            makeMotion(identity, uniq, shown);
        }
    } catch (...) {
        ::close(fd_);
        fd_ = -1;
        throw;
    }
    awaitAccess();
}

void VirtualPad::makeMotion(const std::string& identity, const std::string& uniq,
                            std::string_view shown) {
    motionFd_ = ::open("/dev/uinput", O_RDWR | O_NONBLOCK | O_CLOEXEC);
    check(motionFd_, "open /dev/uinput");
    try {
        check(ioctl(motionFd_, UI_SET_EVBIT, EV_ABS), "UI_SET_EVBIT EV_ABS");
        check(ioctl(motionFd_, UI_SET_EVBIT, EV_MSC), "UI_SET_EVBIT EV_MSC");
        check(ioctl(motionFd_, UI_SET_MSCBIT, MSC_TIMESTAMP), "UI_SET_MSCBIT");
        check(ioctl(motionFd_, UI_SET_PROPBIT, INPUT_PROP_ACCELEROMETER), "UI_SET_PROPBIT");
        for (const int code : {ABS_X, ABS_Y, ABS_Z, ABS_RX, ABS_RY, ABS_RZ}) {
            const bool gyro = code >= ABS_RX;
            check(ioctl(motionFd_, UI_SET_ABSBIT, code), "UI_SET_ABSBIT");
            uinput_abs_setup setup{};
            setup.code = static_cast<std::uint16_t>(code);
            setup.absinfo.minimum = gyro ? -gyroRange : -accelRange;
            setup.absinfo.maximum = gyro ? gyroRange : accelRange;
            setup.absinfo.resolution = gyro ? gyroPerDegree : accelPerG;
            check(ioctl(motionFd_, UI_ABS_SETUP, &setup), "UI_ABS_SETUP");
        }
        check(ioctl(motionFd_, UI_SET_PHYS, identity.c_str()), "UI_SET_PHYS");
        check(ioctl(motionFd_, UI_SET_UNIQ, uniq.c_str()), "UI_SET_UNIQ");
        const UsbId id = idOf(kind_);
        uinput_setup setup{};
        setup.id.bustype = bus;
        setup.id.vendor = id.vendor;
        setup.id.product = id.product;
        setup.id.version = version;
        const std::string named = std::string{shown} + std::string{motionSuffix};
        std::copy_n(named.begin(), std::min(named.size(), sizeof(setup.name) - 1), setup.name);
        check(ioctl(motionFd_, UI_DEV_SETUP, &setup), "UI_DEV_SETUP");
        check(ioctl(motionFd_, UI_DEV_CREATE), "UI_DEV_CREATE");
    } catch (...) {
        ::close(motionFd_);
        motionFd_ = -1;
        throw;
    }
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

VirtualPad::VirtualPad(Kind kind, int lent, std::filesystem::path node, int lentMotion)
    : kind_{kind}, node_{std::move(node)}, borrowed_{true} {
    if (isXbox(kind) && !isWireless(kind)) {
        fd_ = lent;
        motionFd_ = lentMotion;
        return;
    }
    reportedWake_ = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    check(reportedWake_, "eventfd");
    // The driver bound when the service made it, so no feature report is asked for again.
    uhid_ = std::make_unique<UhidDevice>(lent, UhidDevice::Features{},
                                         [this](std::span<const std::uint8_t> output) {
                                             reported(output);
                                         });
    if (lentMotion >= 0) {
        uhidMotion_ = std::make_unique<UhidDevice>(lentMotion, UhidDevice::Features{},
                                                   [](std::span<const std::uint8_t> /*output*/) {
                                                   });
    }
}

VirtualPad::~VirtualPad() {
    uhid_.reset();
    uhidMotion_.reset();
    if (reportedWake_ >= 0) {
        ::close(reportedWake_);
    }
    for (const int fd : {motionFd_, fd_}) {
        if (fd >= 0) {
            if (!borrowed_) {
                ioctl(fd, UI_DEV_DESTROY);
            }
            ::close(fd);
        }
    }
}

int VirtualPad::lend() {
    return uhid_ ? uhid_->lend() : ::fcntl(fd_, F_DUPFD_CLOEXEC, 0);
}

int VirtualPad::lendMotion() const {
    if (uhidMotion_) {
        return uhidMotion_->lend();
    }
    return motionFd_ >= 0 ? ::fcntl(motionFd_, F_DUPFD_CLOEXEC, 0) : -1;
}

void VirtualPad::reclaim() {
    if (uhid_) {
        uhid_->reclaim();
    }
    if (uhidMotion_) {
        uhidMotion_->reclaim();
    }
}

int VirtualPad::rumbleFd() const noexcept {
    return uhid_ ? reportedWake_ : fd_;
}

void VirtualPad::reported(std::span<const std::uint8_t> output) {
    const std::optional<Rumble> rumble =
        isXbox(kind_) ? XboxReport::rumbleOf(output) : DualShock4Report::rumbleOf(output);
    if (!rumble) {
        return;
    }
    {
        const std::lock_guard lock{reportedMutex_};
        reported_ = rumble;
    }
    const std::uint64_t one = 1;
    [[maybe_unused]] const auto woken = ::write(reportedWake_, &one, sizeof(one));
}

std::optional<Rumble> VirtualPad::takeRumble() {
    if (uhid_) {
        std::uint64_t count = 0;
        [[maybe_unused]] const auto drained = ::read(reportedWake_, &count, sizeof(count));
        const std::lock_guard lock{reportedMutex_};
        return std::exchange(reported_, std::nullopt);
    }
    std::optional<Rumble> latest;
    input_event event{};
    while (::read(fd_, &event, sizeof(event)) == static_cast<ssize_t>(sizeof(event))) {
        std::optional<Rumble> changed;
        if (event.type == EV_UINPUT && event.code == UI_FF_UPLOAD) {
            uinput_ff_upload upload{};
            upload.request_id = static_cast<std::uint32_t>(event.value);
            if (ioctl(fd_, UI_BEGIN_FF_UPLOAD, &upload) < 0) {
                continue;
            }
            changed = effects_.upload(upload.effect);
            upload.retval = 0;
            ioctl(fd_, UI_END_FF_UPLOAD, &upload);
        } else if (event.type == EV_UINPUT && event.code == UI_FF_ERASE) {
            uinput_ff_erase erase{};
            erase.request_id = static_cast<std::uint32_t>(event.value);
            if (ioctl(fd_, UI_BEGIN_FF_ERASE, &erase) < 0) {
                continue;
            }
            changed = effects_.erase(static_cast<std::int16_t>(erase.effect_id));
            erase.retval = 0;
            ioctl(fd_, UI_END_FF_ERASE, &erase);
        } else if (event.type == EV_FF && event.code == FF_GAIN) {
            // uinput passes on every pad's FF_GAIN; only a service pad declares one.
            if (!serves_.empty()) {
                strength_ = rumblePercent(event.value);
            }
        } else if (event.type == EV_FF) {
            changed = effects_.play(static_cast<std::int16_t>(event.code), event.value);
        }
        if (changed) {
            latest = changed;
        }
    }
    return latest;
}

void VirtualPad::write(const std::vector<PadEvent>& events) {
    if (!uhid_) {
        writeUinput(fd_, events);
        return;
    }
    if (isXbox(kind_)) {
        for (const PadEvent& event : events) {
            if (xboxReport_.apply(event)) {
                uhid_->input(xboxReport_.input());
            }
        }
        return;
    }
    for (const PadEvent& event : events) {
        if (report_.apply(event)) {
            uhid_->input(report_.input());
        }
    }
}

void VirtualPad::move(const Motion& motion) {
    moved_ = motion;
    if (uhidMotion_) {
        uhidMotion_->input(XboxReport::motionInput(motion));
        return;
    }
    if (uhid_) {
        report_.setMotion(motion);
        uhid_->input(report_.input());
        return;
    }
    if (motionFd_ < 0) {
        return;
    }
    std::vector<PadEvent> events;
    events.reserve(8);
    for (std::size_t axis = 0; axis < 3; ++axis) {
        events.push_back({EV_ABS, static_cast<std::uint16_t>(ABS_X + axis), motion.accel.at(axis)});
        events.push_back({EV_ABS, static_cast<std::uint16_t>(ABS_RX + axis), motion.gyro.at(axis)});
    }
    // MSC_TIMESTAMP is 32 bits of microseconds, wrapping as a kernel driver's does.
    events.push_back({EV_MSC, MSC_TIMESTAMP,
                      static_cast<std::int32_t>(static_cast<std::uint32_t>(motion.timestampUs))});
    events.push_back({EV_SYN, SYN_REPORT, 0});
    writeUinput(motionFd_, events);
}

void VirtualPad::still() {
    if (!hasMotion()) {
        return;
    }
    Motion held = moved_;
    held.gyro = {};
    held.timestampUs =
        static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                                       std::chrono::steady_clock::now().time_since_epoch())
                                       .count());
    move(held);
}

} // namespace opensu::gamepad
