#include "evdev_device.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <climits>
#include <fstream>
#include <string_view>
#include <system_error>
#include <utility>

#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "device/handheld.hpp"
#include "lucent/log.h"
#include "virtual_pad.hpp"

namespace opensu::gamepad {
namespace {

/// Sony's USB vendor id; its pads report their face buttons by position.
constexpr std::uint16_t sonyVendor = 0x054c;
/// Nintendo's USB vendor id; hid-nintendo and hid-wiimote's pads report their face buttons by
/// position (Wii remote parts go through `WiiRemoteLayout`, which emits xpad's order).
constexpr std::uint16_t nintendoVendor = 0x057e;
/// The pad InputPlumber presents for a handheld's own controls while openSU runs
/// (`host::readableTargets`).
constexpr std::string_view inputPlumberPad = "Microsoft X-Box One Elite";
constexpr std::size_t bitsPerLong = sizeof(unsigned long) * CHAR_BIT;

template <std::size_t Bits>
using BitSet = std::array<unsigned long, (Bits + bitsPerLong - 1) / bitsPerLong>;

template <std::size_t Bits> bool test(const BitSet<Bits>& bits, std::size_t bit) {
    return ((bits[bit / bitsPerLong] >> (bit % bitsPerLong)) & 1UL) != 0;
}

std::string readString(int fd, unsigned long request) {
    std::array<char, 256> buffer{};
    if (ioctl(fd, request, buffer.data()) < 0) {
        return {};
    }
    return std::string{buffer.data()};
}

/// Whether `node` is a device a program made (uinput), not hardware.
bool virtualNode(const std::filesystem::path& node) {
    std::error_code failed;
    const std::filesystem::path real = std::filesystem::canonical(node, failed);
    if (failed) {
        return false;
    }
    const std::filesystem::path device = std::filesystem::canonical(
        std::filesystem::path{"/sys/class/input"} / real.filename() / "device", failed);
    return !failed && device.string().starts_with("/sys/devices/virtual/");
}

/// The device the kernel made input node `node` for, from sysfs; empty when there is none.
std::filesystem::path parentOf(const std::filesystem::path& node) {
    std::error_code failed;
    // A hidden run reads links to the nodes.
    const std::filesystem::path real = std::filesystem::canonical(node, failed);
    if (failed) {
        return {};
    }
    const std::filesystem::path parent = std::filesystem::canonical(
        std::filesystem::path{"/sys/class/input"} / real.filename() / "device" / "device", failed);
    return failed ? std::filesystem::path{} : parent;
}

/// The first line of the sysfs file `file`, or empty.
std::string firstLine(const std::filesystem::path& file) {
    std::ifstream in{file};
    std::string line;
    std::getline(in, line);
    return line;
}

/// The `HID_PHYS` of the HID device behind input node `node`, or empty.
std::string hidPhysOf(const std::filesystem::path& node) {
    const std::filesystem::path parent = parentOf(node);
    if (parent.empty()) {
        return {};
    }
    std::ifstream in{parent / "uevent"};
    constexpr std::string_view key{"HID_PHYS="};
    for (std::string line; std::getline(in, line);) {
        if (line.starts_with(key)) {
            return line.substr(key.size());
        }
    }
    return {};
}

std::uint16_t hexOf(const std::string& text) {
    std::uint16_t value = 0;
    std::from_chars(text.data(), text.data() + text.size(), value, 16);
    return value;
}

/// What the player is shown for the device `name` at `node`: InputPlumber's pad by the handheld's
/// family, any other by its name.
std::string shownNameOf(const std::string& name, const std::filesystem::path& node) {
    if (name.starts_with(inputPlumberPad) && virtualNode(node)) {
        if (std::string family = device::family(); !family.empty()) {
            return family;
        }
    }
    return name;
}

/// Warns of a failed open, but not of a node that is not ours to read (keyboards and the like) or
/// one already gone (udev touches a node as it removes it).
void warnUnlessExpected(const std::system_error& failure) {
    const std::error_code code = failure.code();
    if (code != std::errc::permission_denied && code != std::errc::no_such_file_or_directory &&
        code != std::errc::no_such_device) {
        lucent::warn("gamepad", "{}", failure.what());
    }
}

} // namespace

bool EvdevDevice::servedAt(const std::filesystem::path& node) {
    std::error_code failed;
    const std::filesystem::path real = std::filesystem::canonical(node, failed);
    if (failed) {
        return false;
    }
    std::filesystem::path event = real;
    if (real.filename().string().starts_with("js")) {
        // A joystick node is its pad's: the event node beside it says.
        event.clear();
        const std::filesystem::path device =
            std::filesystem::path{"/sys/class/input"} / real.filename() / "device";
        for (const auto& entry : std::filesystem::directory_iterator{device, failed}) {
            if (entry.path().filename().string().starts_with("event")) {
                event = real.parent_path() / entry.path().filename();
            }
        }
    }
    if (event.empty()) {
        return false;
    }
    try {
        return EvdevDevice{event}.servable(OwnVirtualPads::Skip);
    } catch (const std::system_error&) {
        return false;
    }
}

std::optional<WiiRemotePart> EvdevDevice::wiiRemotePartAt(const std::filesystem::path& node) {
    std::error_code failed;
    const std::filesystem::path real = std::filesystem::canonical(node, failed);
    if (failed) {
        return std::nullopt;
    }
    const std::filesystem::path device =
        std::filesystem::path{"/sys/class/input"} / real.filename() / "device";
    return wiiRemotePartOf(hexOf(firstLine(device / "id" / "vendor")),
                           hexOf(firstLine(device / "id" / "product")), firstLine(device / "name"));
}

EvdevDevice::EvdevDevice(const std::filesystem::path& node)
    : EvdevDevice{::open(node.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC), node} {
}

EvdevDevice::EvdevDevice(int fd, const std::filesystem::path& node) : fd_{fd}, node_{node} {
    if (fd_ < 0) {
        throw std::system_error{errno, std::generic_category(), "open " + node.string()};
    }
    name_ = readString(fd_, EVIOCGNAME(256));
    shownName_ = shownNameOf(name_, node);
    phys_ = readString(fd_, EVIOCGPHYS(256));
    if (phys_.empty()) {
        // hid-playstation leaves its nodes' phys empty; the HID device carries the one it was made
        // with, which is how a service DualShock 4 is told apart.
        phys_ = hidPhysOf(node);
    }
    uniq_ = readString(fd_, EVIOCGUNIQ(256));
    input_id id{};
    if (ioctl(fd_, EVIOCGID, &id) == 0) {
        vendor_ = id.vendor;
        product_ = id.product;
    }
    parent_ = parentOf(node);
    wholeHandheld_ = device::wholeHandheldPad(node);
    if (parent_.empty() && !phys_.empty()) {
        parent_ = "phys:" + phys_;
    }

    BitSet<KEY_CNT> keys{};
    BitSet<ABS_CNT> axes{};
    ioctl(fd_, EVIOCGBIT(EV_KEY, sizeof(keys)), keys.data());
    ioctl(fd_, EVIOCGBIT(EV_ABS, sizeof(axes)), axes.data());
    for (std::size_t code = 0; code < KEY_CNT; ++code) {
        if (test<KEY_CNT>(keys, code)) {
            capabilities_.keys.insert(static_cast<std::uint16_t>(code));
        }
    }
    capabilities_.positionalFaces = vendor_ == sonyVendor || vendor_ == nintendoVendor;
    BitSet<INPUT_PROP_CNT> properties{};
    ioctl(fd_, EVIOCGPROP(sizeof(properties)), properties.data());
    motion_ = test<INPUT_PROP_CNT>(properties, INPUT_PROP_ACCELEROMETER);
    for (std::size_t code = 0; code < ABS_CNT; ++code) {
        input_absinfo info{};
        if (test<ABS_CNT>(axes, code) && ioctl(fd_, EVIOCGABS(code), &info) == 0) {
            capabilities_.axes[static_cast<std::uint16_t>(code)] = {info.minimum, info.maximum};
            resolutions_[static_cast<std::uint16_t>(code)] = info.resolution;
        }
    }
}

EvdevDevice::EvdevDevice(EvdevDevice&& other) noexcept
    : fd_{std::exchange(other.fd_, -1)}, node_{std::move(other.node_)},
      name_{std::move(other.name_)}, shownName_{std::move(other.shownName_)},
      phys_{std::move(other.phys_)}, uniq_{std::move(other.uniq_)}, vendor_{other.vendor_},
      product_{other.product_}, parent_{std::move(other.parent_)},
      capabilities_{std::move(other.capabilities_)}, motion_{other.motion_},
      resyncing_{other.resyncing_}, wholeHandheld_{other.wholeHandheld_},
      resolutions_{std::move(other.resolutions_)} {
}

EvdevDevice& EvdevDevice::operator=(EvdevDevice&& other) noexcept {
    if (this != &other) {
        if (fd_ >= 0) {
            ::close(fd_);
        }
        fd_ = std::exchange(other.fd_, -1);
        node_ = std::move(other.node_);
        name_ = std::move(other.name_);
        shownName_ = std::move(other.shownName_);
        phys_ = std::move(other.phys_);
        uniq_ = std::move(other.uniq_);
        vendor_ = other.vendor_;
        product_ = other.product_;
        parent_ = std::move(other.parent_);
        capabilities_ = std::move(other.capabilities_);
        motion_ = other.motion_;
        resyncing_ = other.resyncing_;
        wholeHandheld_ = other.wholeHandheld_;
        resolutions_ = std::move(other.resolutions_);
    }
    return *this;
}

EvdevDevice::~EvdevDevice() {
    if (fd_ >= 0) {
        ::close(fd_);
    }
}

bool EvdevDevice::isPad(OwnVirtualPads own) const {
    // Steam Input's virtual gamepad, which Steam feeds from a pad opensu already reads.
    constexpr std::uint16_t valve = 0x28de;
    constexpr std::uint16_t steamVirtualGamepad = 0x11ff;
    return (capabilities_.isGamepad() || wiiRemotePart() || joyConSide()) &&
           (own == OwnVirtualPads::Read || !VirtualPad::isOwn(name_, phys_)) &&
           !(vendor_ == valve && product_ == steamVirtualGamepad) &&
           !phys_.starts_with(leftAlonePhys);
}

bool EvdevDevice::servable(OwnVirtualPads own) const {
    // Joy-Cons join in the shell, which reads them itself.
    return isPad(own) && !wiiRemotePart() && !joyConSide() &&
           VirtualPad::servedNode(phys_).empty() &&
           !name_.starts_with(VirtualPad::serviceDualShock4Name);
}

std::optional<WiiRemotePart> EvdevDevice::wiiRemotePart() const {
    return wiiRemotePartOf(vendor_, product_, name_);
}

std::optional<JoyConSide> EvdevDevice::joyConSide() const {
    return joyConSideOf(vendor_, product_);
}

std::int32_t EvdevDevice::resolution(std::uint16_t code) const {
    const auto found = resolutions_.find(code);
    return found != resolutions_.end() ? found->second : 0;
}

std::optional<EvdevDevice> EvdevDevice::openMotion(const std::filesystem::path& node) {
    try {
        EvdevDevice device{node};
        if (device.isMotion() && !VirtualPad::isOwn(device.name_, device.phys_) &&
            VirtualPad::servedNode(device.phys_).empty()) {
            return device;
        }
    } catch (const std::system_error& failure) {
        warnUnlessExpected(failure);
    }
    return std::nullopt;
}

std::optional<EvdevDevice> EvdevDevice::openPad(const std::filesystem::path& node,
                                                OwnVirtualPads own) {
    try {
        EvdevDevice device{node};
        if (device.isPad(own)) {
            return device;
        }
    } catch (const std::system_error& failure) {
        warnUnlessExpected(failure);
    }
    return std::nullopt;
}

void EvdevDevice::ungrab() {
    ioctl(fd_, EVIOCGRAB, 0);
}

EvdevDevice::Grab EvdevDevice::grab() {
    if (ioctl(fd_, EVIOCGRAB, 1) == 0) {
        return Grab::Held;
    }
    if (errno == EBUSY) {
        return Grab::Elsewhere;
    }
    lucent::warn("gamepad", "cannot grab {} ({}): {}", name_, node_.string(),
                 std::generic_category().message(errno));
    return Grab::Failed;
}

std::vector<PadEvent> EvdevDevice::state() const {
    std::vector<PadEvent> events;
    BitSet<KEY_CNT> held{};
    if (ioctl(fd_, EVIOCGKEY(sizeof(held)), held.data()) >= 0) {
        for (const auto key : capabilities_.keys) {
            events.push_back(PadEvent{EV_KEY, key, test<KEY_CNT>(held, key) ? 1 : 0});
        }
    }
    for (const auto& [axis, range] : capabilities_.axes) {
        input_absinfo info{};
        if (ioctl(fd_, EVIOCGABS(axis), &info) == 0) {
            events.push_back(PadEvent{EV_ABS, axis, info.value});
        }
    }
    events.push_back(PadEvent{EV_SYN, SYN_REPORT, 0});
    return events;
}

bool EvdevDevice::read(std::vector<PadEvent>& out) {
    std::array<input_event, 64> buffer{};
    for (;;) {
        const ssize_t got = ::read(fd_, buffer.data(), sizeof(buffer));
        if (got < 0) {
            return errno == EAGAIN || errno == EINTR;
        }
        if (got == 0) {
            return false;
        }
        const auto count = static_cast<std::size_t>(got) / sizeof(input_event);
        for (std::size_t i = 0; i < count; ++i) {
            const input_event& event = buffer[i];
            if (event.type == EV_SYN && event.code == SYN_DROPPED) {
                // The kernel's queue overflowed: the frame in hand and everything up to the next
                // report are incomplete, and the device's own state replaces them.
                const auto frameEnd =
                    std::ranges::find_if(out.rbegin(), out.rend(), [](const PadEvent& e) {
                        return e.type == EV_SYN && e.code == SYN_REPORT;
                    });
                out.erase(frameEnd.base(), out.end());
                resyncing_ = true;
                continue;
            }
            if (resyncing_) {
                if (event.type == EV_SYN && event.code == SYN_REPORT) {
                    resyncing_ = false;
                    const std::vector<PadEvent> now = state();
                    out.insert(out.end(), now.begin(), now.end());
                    lucent::warn("gamepad", "{} dropped events; its state was read again", name_);
                }
                continue;
            }
            out.push_back(PadEvent{event.type, event.code, event.value});
        }
    }
}

} // namespace opensu::gamepad
