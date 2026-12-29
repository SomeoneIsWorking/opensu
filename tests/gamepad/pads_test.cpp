// EvdevPads against real devices: uinput pads stand in for controllers, and the test reads the
// virtual pad a game would read. Every device is found by the uinput descriptor that made it, never
// by name, and every EvdevPads reads a private directory linking only the test's own nodes, so a
// second run or any other controller on the machine is never opened, read or grabbed. The fake
// pads carry openSU's virtual pad mark, so a running openSU leaves them alone. A
// DolphinBar's slot is a pseudo-terminal under a private bar tree, a stand-in remote on its far
// end.
#include "evdev_pads.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <cstdlib>
#include <fcntl.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "check.hpp"
#include "fake_bar_remote.hpp"
#include "pad_service_lock.hpp"
#include "support/test_main.hpp"
#include "virtual_keyboard.hpp"

namespace {

using namespace std::chrono_literals;
using opensu::gamepad::Button;
using opensu::gamepad::Chord;
using opensu::gamepad::ChordTriggers;
using opensu::gamepad::Claim;
using opensu::gamepad::EvdevDevice;
using opensu::gamepad::EvdevPads;
using opensu::gamepad::Event;
using opensu::gamepad::ForwardMap;
using opensu::gamepad::HeldPads;
using opensu::gamepad::JoyCons;
using opensu::gamepad::KeptPads;
using opensu::gamepad::OwnVirtualPads;
using opensu::gamepad::PadAxes;
using opensu::gamepad::PadCalibration;
using opensu::gamepad::PadEvent;
using opensu::gamepad::PadInfo;
using opensu::gamepad::PadReader;
using opensu::gamepad::PadServiceLock;
using opensu::gamepad::PadShown;
using opensu::gamepad::VirtualKeyboard;
using opensu::gamepad::VirtualPad;
using opensu::gamepad::WiiRemoteHold;
using opensu::test::expect;
using opensu::test::fail;
using opensu::test::FakeBarRemote;
namespace fs = std::filesystem;

/// The most a wait for something that comes takes: a loaded machine schedules late.
constexpr auto patience = 20s;

/// The event node of the uinput device made through `fd`, once it is open to this user. No node
/// is opened to find it.
fs::path nodeOf(int fd) {
    std::array<char, 64> sysname{};
    expect(ioctl(fd, UI_GET_SYSNAME(sysname.size()), sysname.data()) >= 0,
           "uinput names its device");
    const fs::path device = fs::path{"/sys/devices/virtual/input"} / sysname.data();
    const auto deadline = std::chrono::steady_clock::now() + patience;
    while (std::chrono::steady_clock::now() < deadline) {
        std::error_code error;
        for (const auto& entry : fs::directory_iterator{device, error}) {
            const std::string leaf = entry.path().filename().string();
            if (leaf.starts_with("event") && ::access(("/dev/input/" + leaf).c_str(), R_OK) == 0) {
                return "/dev/input/" + leaf;
            }
        }
        std::this_thread::sleep_for(20ms);
    }
    fail("the test's node appears");
}

/// The nodes of every uinput device this process holds open, except `besides`: the virtual pads
/// its EvdevPads made, never another process's.
std::vector<fs::path> ownUinputNodes(const std::vector<fs::path>& besides) {
    std::vector<fs::path> nodes;
    for (const auto& entry : fs::directory_iterator{"/proc/self/fd"}) {
        std::error_code error;
        if (fs::read_symlink(entry.path(), error) != "/dev/uinput") {
            continue;
        }
        const fs::path node = nodeOf(std::stoi(entry.path().filename().string()));
        if (std::ranges::find(besides, node) == besides.end()) {
            nodes.push_back(node);
        }
    }
    // A descriptor lent within the process is the same node.
    std::ranges::sort(nodes);
    nodes.erase(std::ranges::unique(nodes).begin(), nodes.end());
    return nodes;
}

std::vector<EvdevDevice> openAll(const std::vector<fs::path>& nodes) {
    std::vector<EvdevDevice> devices;
    devices.reserve(nodes.size());
    for (const fs::path& node : nodes) {
        devices.emplace_back(node);
    }
    return devices;
}

/// A directory of links to the nodes an EvdevPads may read.
class InputDir {
  public:
    explicit InputDir(std::string_view tag)
        : path_{fs::path{OPENSU_TEST_SCRATCH} /
                ("pads-" + std::string{tag} + "-" + std::to_string(::getpid()))} {
        fs::remove_all(path_);
        fs::create_directories(path_);
    }
    InputDir(const InputDir&) = delete;
    InputDir& operator=(const InputDir&) = delete;
    ~InputDir() {
        std::error_code ignored;
        fs::remove_all(path_, ignored);
    }

    [[nodiscard]] const fs::path& path() const {
        return path_;
    }
    /// Links `node` in, as udev would add it; returns the link.
    fs::path add(const fs::path& node) const {
        const fs::path link = path_ / node.filename();
        fs::remove(link);
        fs::create_symlink(node, link);
        return link;
    }

  private:
    fs::path path_;
};

/// A DualSense-shaped controller: 0..255 sticks, a hat, Guide, and a digital L2 as a Switch pad
/// has.
class FakePad {
  public:
    FakePad(const char* name, std::uint16_t vendor, std::uint16_t product,
            std::string_view phys = VirtualPad::phys) {
        fd_ = ::open("/dev/uinput", O_WRONLY | O_CLOEXEC);
        expect(fd_ >= 0, "/dev/uinput opens");
        ioctl(fd_, UI_SET_EVBIT, EV_KEY);
        ioctl(fd_, UI_SET_EVBIT, EV_ABS);
        for (const int key : {BTN_SOUTH, BTN_EAST, BTN_NORTH, BTN_WEST, BTN_MODE, BTN_TL2}) {
            ioctl(fd_, UI_SET_KEYBIT, key);
        }
        for (const int axis : {ABS_X, ABS_Y, ABS_HAT0X, ABS_HAT0Y}) {
            ioctl(fd_, UI_SET_ABSBIT, axis);
            uinput_abs_setup setup{};
            setup.code = static_cast<std::uint16_t>(axis);
            const bool hat = axis == ABS_HAT0X || axis == ABS_HAT0Y;
            setup.absinfo.minimum = hat ? -1 : 0;
            setup.absinfo.maximum = hat ? 1 : 255;
            setup.absinfo.value = hat ? 0 : 128;
            ioctl(fd_, UI_ABS_SETUP, &setup);
        }
        ioctl(fd_, UI_SET_PHYS, std::string{phys}.c_str());
        uinput_setup setup{};
        setup.id.bustype = BUS_USB;
        setup.id.vendor = vendor;
        setup.id.product = product;
        std::snprintf(setup.name, sizeof(setup.name), "%s", name);
        expect(ioctl(fd_, UI_DEV_SETUP, &setup) == 0, "the fake pad is set up");
        expect(ioctl(fd_, UI_DEV_CREATE) == 0, "the fake pad is created");
        node_ = nodeOf(fd_);
    }
    FakePad(const FakePad&) = delete;
    FakePad& operator=(const FakePad&) = delete;
    ~FakePad() {
        if (fd_ >= 0) {
            ioctl(fd_, UI_DEV_DESTROY);
            ::close(fd_);
        }
    }

    [[nodiscard]] const fs::path& node() const {
        return node_;
    }

    void send(std::vector<PadEvent> events) const {
        events.push_back(PadEvent{EV_SYN, SYN_REPORT, 0});
        for (const PadEvent& event : events) {
            input_event out{};
            out.type = event.type;
            out.code = event.code;
            out.value = event.value;
            expect(::write(fd_, &out, sizeof(out)) == sizeof(out), "the fake pad takes input");
        }
    }

  private:
    int fd_{-1};
    fs::path node_;
};

/// A Joy-Con half as hid-nintendo makes it: Nintendo's ids, one stick, its buttons.
class FakeJoyCon {
  public:
    explicit FakeJoyCon(bool left) {
        fd_ = ::open("/dev/uinput", O_WRONLY | O_CLOEXEC);
        expect(fd_ >= 0, "/dev/uinput opens");
        ioctl(fd_, UI_SET_EVBIT, EV_KEY);
        ioctl(fd_, UI_SET_EVBIT, EV_ABS);
        const std::vector<int> keys =
            left ? std::vector<int>{BTN_DPAD_UP, BTN_DPAD_DOWN, BTN_DPAD_LEFT, BTN_DPAD_RIGHT,
                                    BTN_TL,      BTN_TL2,       BTN_SELECT,    BTN_THUMBL,
                                    BTN_Z,       BTN_TR,        BTN_TR2}
                 : std::vector<int>{BTN_SOUTH, BTN_EAST,   BTN_NORTH, BTN_WEST, BTN_TR, BTN_TR2,
                                    BTN_START, BTN_THUMBR, BTN_MODE,  BTN_TL,   BTN_TL2};
        for (const int key : keys) {
            ioctl(fd_, UI_SET_KEYBIT, key);
        }
        for (const int axis :
             left ? std::vector<int>{ABS_X, ABS_Y} : std::vector<int>{ABS_RX, ABS_RY}) {
            ioctl(fd_, UI_SET_ABSBIT, axis);
            uinput_abs_setup setup{};
            setup.code = static_cast<std::uint16_t>(axis);
            setup.absinfo.minimum = -32767;
            setup.absinfo.maximum = 32767;
            ioctl(fd_, UI_ABS_SETUP, &setup);
        }
        ioctl(fd_, UI_SET_PHYS, std::string{VirtualPad::phys}.c_str());
        uinput_setup setup{};
        setup.id.bustype = BUS_BLUETOOTH;
        setup.id.vendor = 0x057e;
        setup.id.product = left ? 0x2006 : 0x2007;
        std::snprintf(setup.name, sizeof(setup.name), "%s",
                      left ? "opensu Joy-Con (L)" : "opensu Joy-Con (R)");
        expect(ioctl(fd_, UI_DEV_SETUP, &setup) == 0, "the fake Joy-Con is set up");
        expect(ioctl(fd_, UI_DEV_CREATE) == 0, "the fake Joy-Con is created");
        node_ = nodeOf(fd_);
    }
    FakeJoyCon(const FakeJoyCon&) = delete;
    FakeJoyCon& operator=(const FakeJoyCon&) = delete;
    ~FakeJoyCon() {
        ioctl(fd_, UI_DEV_DESTROY);
        ::close(fd_);
    }

    [[nodiscard]] const fs::path& node() const {
        return node_;
    }

    void press(int key, std::int32_t value) const {
        input_event out{};
        out.type = EV_KEY;
        out.code = static_cast<std::uint16_t>(key);
        out.value = value;
        expect(::write(fd_, &out, sizeof(out)) == sizeof(out), "the fake Joy-Con takes input");
        out = input_event{};
        out.type = EV_SYN;
        out.code = SYN_REPORT;
        expect(::write(fd_, &out, sizeof(out)) == sizeof(out), "and its report ends");
    }

  private:
    int fd_{-1};
    fs::path node_;
};

/// A Bluetooth Wii Remote's buttons as hid-wiimote makes them: keys only, Nintendo's ids.
class FakeWiiRemote {
  public:
    FakeWiiRemote() {
        fd_ = ::open("/dev/uinput", O_WRONLY | O_CLOEXEC);
        expect(fd_ >= 0, "/dev/uinput opens");
        ioctl(fd_, UI_SET_EVBIT, EV_KEY);
        for (const int key : {KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_NEXT, KEY_PREVIOUS, BTN_1,
                              BTN_2, BTN_A, BTN_B, BTN_MODE}) {
            ioctl(fd_, UI_SET_KEYBIT, key);
        }
        ioctl(fd_, UI_SET_PHYS, std::string{VirtualPad::phys}.c_str());
        uinput_setup setup{};
        setup.id.bustype = BUS_BLUETOOTH;
        setup.id.vendor = 0x057e;
        setup.id.product = 0x0306;
        std::snprintf(setup.name, sizeof(setup.name), "%s", "Nintendo Wii Remote");
        expect(ioctl(fd_, UI_DEV_SETUP, &setup) == 0, "the fake remote is set up");
        expect(ioctl(fd_, UI_DEV_CREATE) == 0, "the fake remote is created");
        node_ = nodeOf(fd_);
    }
    FakeWiiRemote(const FakeWiiRemote&) = delete;
    FakeWiiRemote& operator=(const FakeWiiRemote&) = delete;
    ~FakeWiiRemote() {
        ioctl(fd_, UI_DEV_DESTROY);
        ::close(fd_);
    }

    [[nodiscard]] const fs::path& node() const {
        return node_;
    }

    void press(std::uint16_t key, std::int32_t value) const {
        for (const input_event out :
             {input_event{{}, EV_KEY, key, value}, input_event{{}, EV_SYN, SYN_REPORT, 0}}) {
            expect(::write(fd_, &out, sizeof(out)) == sizeof(out), "the fake remote takes input");
        }
    }

  private:
    int fd_{-1};
    fs::path node_;
};

/// A Wii Remote's IR camera as hid-wiimote makes it: four dots, Nintendo's ids; it shares the fake
/// remote's phys, as a real camera shares its remote's parent device.
class FakeWiiCamera {
  public:
    FakeWiiCamera() {
        fd_ = ::open("/dev/uinput", O_WRONLY | O_CLOEXEC);
        expect(fd_ >= 0, "/dev/uinput opens");
        ioctl(fd_, UI_SET_EVBIT, EV_ABS);
        for (int axis = ABS_HAT0X; axis <= ABS_HAT3Y; ++axis) {
            ioctl(fd_, UI_SET_ABSBIT, axis);
            uinput_abs_setup setup{};
            setup.code = static_cast<std::uint16_t>(axis);
            setup.absinfo.minimum = 0;
            setup.absinfo.maximum = (axis - ABS_HAT0X) % 2 == 0 ? 1023 : 767;
            setup.absinfo.value = 1023;
            ioctl(fd_, UI_ABS_SETUP, &setup);
        }
        ioctl(fd_, UI_SET_PHYS, std::string{VirtualPad::phys}.c_str());
        uinput_setup setup{};
        setup.id.bustype = BUS_BLUETOOTH;
        setup.id.vendor = 0x057e;
        setup.id.product = 0x0306;
        std::snprintf(setup.name, sizeof(setup.name), "%s", "Nintendo Wii Remote IR");
        expect(ioctl(fd_, UI_DEV_SETUP, &setup) == 0, "the fake camera is set up");
        expect(ioctl(fd_, UI_DEV_CREATE) == 0, "the fake camera is created");
        node_ = nodeOf(fd_);
    }
    FakeWiiCamera(const FakeWiiCamera&) = delete;
    FakeWiiCamera& operator=(const FakeWiiCamera&) = delete;
    ~FakeWiiCamera() {
        ioctl(fd_, UI_DEV_DESTROY);
        ::close(fd_);
    }

    [[nodiscard]] const fs::path& node() const {
        return node_;
    }

    /// The sensor bar's two ends seen at `left` and `right` across, `down` down.
    void see(std::int32_t left, std::int32_t right, std::int32_t down) const {
        for (const input_event out :
             {input_event{{}, EV_ABS, ABS_HAT0X, left}, input_event{{}, EV_ABS, ABS_HAT0Y, down},
              input_event{{}, EV_ABS, ABS_HAT1X, right}, input_event{{}, EV_ABS, ABS_HAT1Y, down},
              input_event{{}, EV_SYN, SYN_REPORT, 0}}) {
            expect(::write(fd_, &out, sizeof(out)) == sizeof(out), "the fake camera takes input");
        }
    }

  private:
    int fd_{-1};
    fs::path node_;
};

/// A Classic Controller plugged into the fake remote, as hid-wiimote makes its device: its buttons
/// by their labels, both sticks and the triggers' travel at +-30; it shares the remote's phys.
class FakeWiiClassic {
  public:
    FakeWiiClassic() {
        fd_ = ::open("/dev/uinput", O_WRONLY | O_CLOEXEC);
        expect(fd_ >= 0, "/dev/uinput opens");
        ioctl(fd_, UI_SET_EVBIT, EV_KEY);
        for (const int key :
             {BTN_A, BTN_B, BTN_X, BTN_Y, BTN_TL, BTN_TR, BTN_TL2, BTN_TR2, KEY_NEXT, KEY_PREVIOUS,
              BTN_MODE, KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT}) {
            ioctl(fd_, UI_SET_KEYBIT, key);
        }
        ioctl(fd_, UI_SET_EVBIT, EV_ABS);
        for (int axis = ABS_HAT1X; axis <= ABS_HAT3Y; ++axis) {
            ioctl(fd_, UI_SET_ABSBIT, axis);
            uinput_abs_setup setup{};
            setup.code = static_cast<std::uint16_t>(axis);
            setup.absinfo.minimum = -30;
            setup.absinfo.maximum = 30;
            ioctl(fd_, UI_ABS_SETUP, &setup);
        }
        ioctl(fd_, UI_SET_PHYS, std::string{VirtualPad::phys}.c_str());
        uinput_setup setup{};
        setup.id.bustype = BUS_BLUETOOTH;
        setup.id.vendor = 0x057e;
        setup.id.product = 0x0306;
        std::snprintf(setup.name, sizeof(setup.name), "%s",
                      "Nintendo Wii Remote Classic Controller");
        expect(ioctl(fd_, UI_DEV_SETUP, &setup) == 0, "the fake Classic Controller is set up");
        expect(ioctl(fd_, UI_DEV_CREATE) == 0, "the fake Classic Controller is created");
        node_ = nodeOf(fd_);
    }
    FakeWiiClassic(const FakeWiiClassic&) = delete;
    FakeWiiClassic& operator=(const FakeWiiClassic&) = delete;
    ~FakeWiiClassic() {
        ioctl(fd_, UI_DEV_DESTROY);
        ::close(fd_);
    }

    [[nodiscard]] const fs::path& node() const {
        return node_;
    }

    void press(std::uint16_t key, std::int32_t value) const {
        for (const input_event out :
             {input_event{{}, EV_KEY, key, value}, input_event{{}, EV_SYN, SYN_REPORT, 0}}) {
            expect(::write(fd_, &out, sizeof(out)) == sizeof(out), "the fake Classic takes input");
        }
    }

  private:
    int fd_{-1};
    fs::path node_;
};

/// A DolphinBar in Wii Remote mode with one slot, as `device::HidPlaces` shows it: the slot's HID
/// folder and, for its hidraw node, a raw pseudo-terminal whose far end the test holds.
class FakeBar {
  public:
    explicit FakeBar(std::string_view tag)
        : root_{fs::path{OPENSU_TEST_SCRATCH} /
                ("bar-" + std::string{tag} + "-" + std::to_string(::getpid()))} {
        fs::remove_all(root_);
        const fs::path slot = root_ / "devices" / "0003:057E:0306.0001";
        fs::create_directories(slot / "hidraw" / "hidraw0");
        fs::create_directories(root_ / "dev");
        std::FILE* uevent = std::fopen((slot / "uevent").c_str(), "w");
        expect(uevent != nullptr, "the bar's uevent is written");
        std::fputs("DRIVER=hid-generic\nHID_ID=0003:0000057E:00000306\n"
                   "HID_PHYS=usb-test-1/input0\n",
                   uevent);
        std::fclose(uevent);
        far_ = ::posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
        expect(far_ >= 0 && ::grantpt(far_) == 0 && ::unlockpt(far_) == 0,
               "a pseudo-terminal stands in for the slot");
        node_ = ::ptsname(far_);
        // Held open, so the far end stays while openSU closes the slot.
        near_ = ::open(node_.c_str(), O_RDWR | O_NOCTTY | O_CLOEXEC);
        expect(near_ >= 0 && FakeBarRemote::keepReportsWhole(near_),
               "the slot's end opens and hands over a report a read");
        fs::create_symlink(node_, root_ / "dev" / "hidraw0");
    }
    FakeBar(const FakeBar&) = delete;
    FakeBar& operator=(const FakeBar&) = delete;
    ~FakeBar() {
        ::close(near_);
        ::close(far_);
        std::error_code ignored;
        fs::remove_all(root_, ignored);
    }

    [[nodiscard]] opensu::device::HidPlaces places() const {
        return {.devices = root_ / "devices", .dev = root_ / "dev"};
    }
    /// The slot's node, as the pads name its remote.
    [[nodiscard]] fs::path slotNode() const {
        return root_ / "dev" / "hidraw0";
    }
    /// The terminal behind it.
    [[nodiscard]] const fs::path& terminal() const {
        return node_;
    }
    [[nodiscard]] int far() const {
        return far_;
    }

  private:
    fs::path root_;
    fs::path node_;
    int far_{-1};
    int near_{-1};
};

/// How many times this process holds `node` open (through any link to it).
std::size_t opened(const fs::path& node) {
    std::error_code error;
    const fs::path real = fs::canonical(node, error);
    std::size_t count = 0;
    for (const auto& entry : fs::directory_iterator{"/proc/self/fd"}) {
        if (fs::read_symlink(entry.path(), error) == real) {
            ++count;
        }
    }
    return count;
}

/// A pad's motion sensor node as hid-playstation and hid-nintendo make it: accelerometer and gyro
/// axes, the accelerometer property, no buttons.
class FakeMotion {
  public:
    explicit FakeMotion(const char* name) {
        fd_ = ::open("/dev/uinput", O_WRONLY | O_CLOEXEC);
        expect(fd_ >= 0, "/dev/uinput opens");
        ioctl(fd_, UI_SET_EVBIT, EV_ABS);
        ioctl(fd_, UI_SET_PROPBIT, INPUT_PROP_ACCELEROMETER);
        for (const int axis : {ABS_X, ABS_Y, ABS_Z, ABS_RX, ABS_RY, ABS_RZ}) {
            ioctl(fd_, UI_SET_ABSBIT, axis);
            uinput_abs_setup setup{};
            setup.code = static_cast<std::uint16_t>(axis);
            setup.absinfo.minimum = -32768;
            setup.absinfo.maximum = 32767;
            ioctl(fd_, UI_ABS_SETUP, &setup);
        }
        ioctl(fd_, UI_SET_PHYS, std::string{VirtualPad::phys}.c_str());
        uinput_setup setup{};
        setup.id.bustype = BUS_USB;
        setup.id.vendor = 0x054c;
        setup.id.product = 0x0ce6;
        std::snprintf(setup.name, sizeof(setup.name), "%s", name);
        expect(ioctl(fd_, UI_DEV_SETUP, &setup) == 0, "the fake motion node is set up");
        expect(ioctl(fd_, UI_DEV_CREATE) == 0, "the fake motion node is created");
        node_ = nodeOf(fd_);
    }
    FakeMotion(const FakeMotion&) = delete;
    FakeMotion& operator=(const FakeMotion&) = delete;
    ~FakeMotion() {
        ioctl(fd_, UI_DEV_DESTROY);
        ::close(fd_);
    }

    [[nodiscard]] const fs::path& node() const {
        return node_;
    }

    void tilt(std::int32_t value) const {
        for (const input_event out :
             {input_event{{}, EV_ABS, ABS_RX, value}, input_event{{}, EV_SYN, SYN_REPORT, 0}}) {
            expect(::write(fd_, &out, sizeof(out)) == sizeof(out), "the motion node takes input");
        }
    }

  private:
    int fd_{-1};
    fs::path node_;
};

/// Reads until each of `wanted` has been seen in order, or `patience` runs out.
bool readInOrder(EvdevDevice& device, const std::vector<PadEvent>& wanted) {
    std::vector<PadEvent> seen;
    std::size_t next = 0;
    const auto deadline = std::chrono::steady_clock::now() + patience;
    while (next < wanted.size() && std::chrono::steady_clock::now() < deadline) {
        seen.clear();
        device.read(seen);
        for (const PadEvent& event : seen) {
            if (next < wanted.size() && event == wanted[next]) {
                ++next;
            }
        }
        std::this_thread::sleep_for(5ms);
    }
    return next == wanted.size();
}

/// Collects the pads' events until `done` holds or `patience` runs out.
bool collect(EvdevPads& pads, std::vector<Event>& seen, const std::function<bool()>& done) {
    const auto deadline = std::chrono::steady_clock::now() + patience;
    while (std::chrono::steady_clock::now() < deadline) {
        for (Event& event : pads.takeEvents()) {
            seen.push_back(std::move(event));
        }
        if (done()) {
            return true;
        }
        std::this_thread::sleep_for(5ms);
    }
    return false;
}

bool has(const std::vector<Event>& seen, Event::Kind kind, const std::string& device) {
    return std::ranges::any_of(seen, [&](const Event& event) {
        return event.kind == kind && event.device == device;
    });
}

bool pressed(const std::vector<Event>& seen, Button button) {
    return std::ranges::any_of(seen, [button](const Event& event) {
        return event.kind == Event::Kind::Button && event.button == button && event.pressed;
    });
}

/// Reads until `wanted` has been seen or `patience` runs out, keeping everything seen.
bool readUntil(EvdevDevice& device, PadEvent wanted, std::vector<PadEvent>& seen) {
    const auto deadline = std::chrono::steady_clock::now() + patience;
    while (std::chrono::steady_clock::now() < deadline) {
        device.read(seen);
        if (std::ranges::find(seen, wanted) != seen.end()) {
            return true;
        }
        std::this_thread::sleep_for(5ms);
    }
    return false;
}

/// The pad node of the input device named `name`.
std::optional<fs::path> namedNode(std::string_view name) {
    for (const auto& entry : fs::directory_iterator{"/sys/class/input"}) {
        std::ifstream in{entry.path() / "device" / "name"};
        std::string line;
        std::getline(in, line);
        if (entry.path().filename().string().starts_with("event") && line == name) {
            return fs::path{"/dev/input"} / entry.path().filename();
        }
    }
    return std::nullopt;
}

/// opensu-pads' reader against a fake pad, then the shell reading the service pad in its place.
void theServiceServesEveryProgram() {
    // Marked as openSU's own, so an openSU running on this machine leaves the fakes alone; the
    // service and shell here read them as `OwnVirtualPads::Read`.
    const FakePad allyPad{"opensu service test pad", 0x045e, 0x028e};
    expect(!EvdevDevice{allyPad.node()}.servable(OwnVirtualPads::Skip),
           "opensu-pads, which skips openSU's own pads, never serves the shell's virtual pads");
    const InputDir serviceInputs{"service"};
    serviceInputs.add(allyPad.node());
    // Not an inputs directory: one inotify watch per directory.
    const InputDir run{"service-run"};
    std::optional<PadServiceLock> lock{std::in_place, run.path()};
    expect(PadServiceLock::held(run.path()), "the service's lock is seen held");
    const std::vector<fs::path> fakes = ownUinputNodes({});
    std::optional<EvdevPads> service{std::in_place,        serviceInputs.path(), std::nullopt,
                                     OwnVirtualPads::Read, PadReader::Service,   run.path()};
    PadCalibration calibration;
    calibration.axes[ABS_X] = {0, 100, 255};
    service->setCalibrations(
        {{opensu::gamepad::calibrationKey("opensu service test pad", ""), calibration}});
    static_cast<void>(service->hold({}, WiiRemoteHold::AsPads, KeptPads::Unseen, PadShown::Xbox));
    const std::vector<fs::path> made = ownUinputNodes(fakes);
    expect(made.size() == 1, "the real pad gets a service pad");
    EvdevDevice servicePad{made.front()};
    expect(servicePad.name() == VirtualPad::serviceName &&
               servicePad.phys() ==
                   std::string{VirtualPad::servicePhys} + allyPad.node().filename().string(),
           "named as the service's, linked to the pad it stands for");
    expect(servicePad.vendor() == 0x045e && servicePad.product() == 0x02ea,
           "with an Xbox id the real pad does not carry");
    expect(!EvdevDevice::servedAt(made.front()),
           "the udev classifier keeps the service pad from the seat");

    allyPad.send({{EV_KEY, BTN_MODE, 1}});
    expect(readInOrder(servicePad, {{EV_KEY, BTN_MODE, 1}}), "Guide reaches every program");
    allyPad.send({{EV_KEY, BTN_MODE, 0}});
    expect(readInOrder(servicePad, {{EV_KEY, BTN_MODE, 0}}), "and its release");
    allyPad.send({{EV_ABS, ABS_X, 100}});
    std::vector<PadEvent> read;
    expect(readUntil(servicePad, {EV_ABS, ABS_X, 0}, read), "the calibrated rest is the centre");

    const std::vector<fs::path> served = ownUinputNodes(fakes);

    // The shell borrows the controller: the real pad, read there, and the service pad, which the
    // shell drives. No node is made for it.
    const InputDir shellInputs{"shell-served"};
    shellInputs.add(allyPad.node());
    shellInputs.add(made.front());
    service->setSessionUser(::getuid());
    std::optional<EvdevPads> shell{std::in_place,        shellInputs.path(), std::nullopt,
                                   OwnVirtualPads::Read, PadReader::Shell,   run.path()};
    std::vector<Event> heard;
    const std::string id = (shellInputs.path() / allyPad.node().filename()).string();
    expect(collect(*shell, heard,
                   [&] {
                       return has(heard, Event::Kind::Connected, "opensu service test pad");
                   }),
           "the shell borrows the pad by the real pad's name");
    const std::vector<PadInfo> listed = shell->connected();
    expect(listed.size() == 1 && listed.front().id == id &&
               listed.front().calibration ==
                   opensu::gamepad::calibrationKey("opensu service test pad", ""),
           "once, as the real pad, under its calibration key");
    expect(ownUinputNodes(fakes).size() == served.size(), "and the shell makes no pad of its own");
    std::vector<PadEvent> drained;
    servicePad.read(drained);

    shell->claim(Claim::Shell);
    allyPad.send({{EV_KEY, BTN_SOUTH, 1}});
    expect(collect(*shell, heard,
                   [&] {
                       return pressed(heard, Button::A);
                   }),
           "the shell reads the real pad");
    allyPad.send({{EV_KEY, BTN_SOUTH, 0}});
    std::this_thread::sleep_for(50ms);
    drained.clear();
    servicePad.read(drained);
    expect(std::ranges::none_of(drained,
                                [](const PadEvent& event) {
                                    return event.type == EV_KEY && event.code == BTN_SOUTH &&
                                           event.value == 1;
                                }),
           "while openSU's menus have it, no program reads the press");

    const HeldPads held = shell->hold({}, WiiRemoteHold::AsPads, KeptPads::Unseen, PadShown::Xbox);
    expect(std::ranges::any_of(held.environment,
                               [](const std::string& entry) {
                                   return entry.find("0x045e/0x02ea") != std::string::npos;
                               }),
           "a game is kept to the service pad");
    allyPad.send({{EV_KEY, BTN_SOUTH, 1}});
    expect(readInOrder(servicePad, {{EV_KEY, BTN_SOUTH, 1}}), "the game plays the service pad");
    allyPad.send({{EV_KEY, BTN_SOUTH, 0}});
    {
        // opensu-retro reads it as its pad and leaves the service's session to the shell.
        const InputDir gameInputs{"game-served"};
        gameInputs.add(made.front());
        EvdevPads game{gameInputs.path(), std::nullopt, OwnVirtualPads::Read};
        std::vector<Event> played;
        expect(collect(game, played,
                       [&] {
                           return has(played, Event::Kind::Connected,
                                      std::string{VirtualPad::serviceName});
                       }),
               "a reader that borrows nothing reads the service pad");
        allyPad.send({{EV_KEY, BTN_SOUTH, 1}});
        expect(collect(game, played,
                       [&] {
                           return pressed(played, Button::A);
                       }),
               "with the real pad's presses");
        allyPad.send({{EV_KEY, BTN_SOUTH, 0}});
        expect(game.connected().size() == 1, "as one pad");
    }
    shell->release(Claim::Free);
    allyPad.send({{EV_KEY, BTN_MODE, 1}});
    expect(readInOrder(servicePad, {{EV_KEY, BTN_MODE, 1}}),
           "with no game, every program reads the pad whole, Guide too");
    allyPad.send({{EV_KEY, BTN_MODE, 0}});

    if (::access("/dev/uhid", W_OK) == 0) {
        // A game set to see a PlayStation pad, beside a service pad that is an Xbox one.
        const HeldPads sony =
            shell->hold({}, WiiRemoteHold::AsPads, KeptPads::Unseen, PadShown::PlayStation);
        expect(std::ranges::none_of(sony.environment,
                                    [](const std::string& entry) {
                                        return entry.find("0x045e/0x02ea,") != std::string::npos &&
                                               entry.find("0x054c/") == std::string::npos;
                                    }),
               "the game is kept to a DualShock 4");
        expect(std::ranges::none_of(sony.environment,
                                    [](const std::string& entry) {
                                        return entry.starts_with("PROTON_DISABLE_HIDRAW");
                                    }),
               "whose raw reports Proton passes on");
        const std::optional<fs::path> node = namedNode(VirtualPad::dualShock4Name);
        expect(node.has_value(), "the shell makes the game a DualShock 4");
        if (node) {
            EvdevDevice dualShock4{*node};
            drained.clear();
            servicePad.read(drained);
            drained.clear();
            allyPad.send({{EV_KEY, BTN_SOUTH, 1}});
            expect(readInOrder(dualShock4, {{EV_KEY, BTN_SOUTH, 1}}), "which has the presses");
            servicePad.read(drained);
            expect(std::ranges::find(drained, PadEvent{EV_KEY, BTN_SOUTH, 1}) == drained.end(),
                   "and the service pad none");
            allyPad.send({{EV_KEY, BTN_SOUTH, 0}});
        }
        shell->release(Claim::Free);
        expect(!namedNode(VirtualPad::dualShock4Name), "the game over, it is gone");
        allyPad.send({{EV_KEY, BTN_WEST, 1}});
        expect(readInOrder(servicePad, {{EV_KEY, BTN_WEST, 1}}), "and the service pad plays again");
        allyPad.send({{EV_KEY, BTN_WEST, 0}});
    }

    // The shell ends without a word: the service takes its devices up again.
    shell.reset();
    // Nothing tells when it has them, and a press before that is nobody's: tapped until one comes.
    drained.clear();
    const auto again = std::chrono::steady_clock::now() + patience;
    const auto playsAgain = [&] {
        servicePad.read(drained);
        return std::ranges::any_of(drained, [](const PadEvent& event) {
            return event.type == EV_KEY && event.code == BTN_EAST && event.value == 1;
        });
    };
    while (!playsAgain() && std::chrono::steady_clock::now() < again) {
        allyPad.send({{EV_KEY, BTN_EAST, 1}});
        std::this_thread::sleep_for(20ms);
        allyPad.send({{EV_KEY, BTN_EAST, 0}});
        std::this_thread::sleep_for(20ms);
    }
    expect(playsAgain(), "the service plays the pad again");
    expect(ownUinputNodes(fakes).size() == served.size(), "with the same service pad");
    expect(EvdevDevice{allyPad.node()}.grab() == EvdevDevice::Grab::Elsewhere,
           "and the real pad still grabbed");
    lock.reset();
    service.reset();
}

/// A pad lent to the shell that leaves: the service lets it go too, or a pad that comes back on the
/// same node is never read.
void theServiceDropsALentPadThatLeaves() {
    std::optional<FakePad> pad{std::in_place, "opensu lent test pad", 0x045e, 0x028e};
    const fs::path node = pad->node();
    const InputDir serviceInputs{"lent"};
    serviceInputs.add(node);
    const InputDir run{"lent-run"};
    const PadServiceLock lock{run.path()};
    EvdevPads service{serviceInputs.path(), std::nullopt, OwnVirtualPads::Read, PadReader::Service,
                      run.path()};
    static_cast<void>(service.hold({}, WiiRemoteHold::AsPads, KeptPads::Unseen, PadShown::Xbox));
    service.setSessionUser(::getuid());
    const InputDir shellInputs{"lent-shell"};
    shellInputs.add(node);
    EvdevPads shell{shellInputs.path(), std::nullopt, OwnVirtualPads::Read, PadReader::Shell,
                    run.path()};
    std::vector<Event> heard;
    expect(collect(shell, heard,
                   [&] {
                       return has(heard, Event::Kind::Connected, "opensu lent test pad");
                   }),
           "the shell borrows the pad");

    pad.reset();
    expect(collect(shell, heard,
                   [&] {
                       return has(heard, Event::Kind::Disconnected, "opensu lent test pad");
                   }),
           "the shell hears it leave");
    const auto deadline = std::chrono::steady_clock::now() + patience;
    while (!service.connected().empty() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(5ms);
    }
    expect(service.connected().empty(), "and the service, which lent it, drops it");
}

/// A pad another reader holds when the service starts (a game's own grab): the service takes it
/// once it is let go.
void theServiceTakesAPadOnceFree() {
    const FakePad pad{"opensu held pad", 0x045e, 0x028e};
    const InputDir inputs{"held"};
    inputs.add(pad.node());
    std::optional<EvdevDevice> holder{std::in_place, pad.node()};
    expect(holder->grab() == EvdevDevice::Grab::Held, "another reader holds the pad");

    const std::vector<fs::path> fakes = ownUinputNodes({});
    const InputDir run{"held-run"};
    const PadServiceLock lock{run.path()};
    EvdevPads service{inputs.path(), std::nullopt, OwnVirtualPads::Read, PadReader::Service,
                      run.path()};
    static_cast<void>(service.hold({}, WiiRemoteHold::AsPads, KeptPads::Unseen, PadShown::Xbox));
    expect(ownUinputNodes(fakes).empty(), "the service gets no pad another reader holds");
    holder.reset();
    std::vector<fs::path> made;
    const auto deadline = std::chrono::steady_clock::now() + patience;
    while (made.empty() && std::chrono::steady_clock::now() < deadline) {
        made = ownUinputNodes(fakes);
        std::this_thread::sleep_for(20ms);
    }
    expect(made.size() == 1, "the service takes the pad once it is free");
}

} // namespace

/// Joy-Cons: a half alone is held sideways; a left and a right half join into one pad by default,
/// and the half left when the other goes plays sideways again.
void joyConsJoinOrPlaySideways(EvdevPads& pads, const InputDir& inputs, std::vector<Event>& seen) {
    const FakeJoyCon right{false};
    inputs.add(right.node());
    seen.clear();
    expect(collect(pads, seen,
                   [&] {
                       return has(seen, Event::Kind::Connected, "opensu Joy-Con (R)");
                   }),
           "a right Joy-Con alone is a pad");
    const auto pressedBy = [&](Button button) {
        return collect(pads, seen, [&] {
            return pressed(seen, button);
        });
    };
    right.press(BTN_EAST, 1);
    expect(pressedBy(Button::A), "held sideways, its A is the south button");
    right.press(BTN_EAST, 0);
    right.press(BTN_SOUTH, 1);
    expect(pressedBy(Button::X), "held sideways, its B is the west button");
    right.press(BTN_SOUTH, 0);
    const auto cons = [&pads](JoyCons state) {
        const std::vector<PadInfo> all = pads.connected();
        return std::ranges::count(all, state, &PadInfo::joyCons);
    };
    const auto becomes = [&](JoyCons state, std::ptrdiff_t count) {
        return collect(pads, seen, [&] {
            return cons(state) == count;
        });
    };
    {
        const FakeJoyCon left{true};
        inputs.add(left.node());
        expect(becomes(JoyCons::Joined, 1), "a left half joins it");
        seen.clear();
        left.press(BTN_DPAD_DOWN, 1);
        right.press(BTN_EAST, 1);
        expect(pressedBy(Button::Down) && pressedBy(Button::B),
               "joined with a left half, the d-pad and the face buttons are upright");
        expect(!has(seen, Event::Kind::Connected, "opensu Joy-Con (L)"), "and the pair is one pad");
        left.press(BTN_DPAD_DOWN, 0);
        right.press(BTN_EAST, 0);
        right.press(BTN_NORTH, 1);
        expect(pressedBy(Button::Y), "joined, its X, the top button, is the pad's north button");
        right.press(BTN_NORTH, 0);
    }
    {
        const FakeJoyCon left{true};
        inputs.add(left.node());
        expect(becomes(JoyCons::Joined, 1), "the pair joins again");
        left.press(BTN_TR, 1);
        left.press(BTN_TR2, 1);
        expect(becomes(JoyCons::Half, 2), "SL and SR together split the pair");
        left.press(BTN_TR, 0);
        left.press(BTN_TR2, 0);
        seen.clear();
        right.press(BTN_EAST, 1);
        expect(pressedBy(Button::A), "each half is a sideways pad then");
        right.press(BTN_EAST, 0);
        left.press(BTN_TL, 1);
        right.press(BTN_TR, 1);
        expect(becomes(JoyCons::Joined, 1) && cons(JoyCons::Half) == 0,
               "L and R together join the halves into one pad");
        left.press(BTN_TL, 0);
        right.press(BTN_TR, 0);
        for (const PadInfo& pad : pads.connected()) {
            pads.joinJoyCons(pad.id, false);
        }
        expect(becomes(JoyCons::Half, 2), "openSU splits the pair as well");
        const std::vector<PadInfo> stood = pads.connected();
        pads.setOrder(movedUp({}, stood, stood.back().id));
        expect(pads.connected().front().id == stood.back().id, "the player's order is theirs");
        seen.clear();
        right.press(BTN_EAST, 1);
        expect(pressedBy(Button::A), "and the pads still play once moved");
        right.press(BTN_EAST, 0);
        for (const PadInfo& pad : pads.connected()) {
            pads.joinJoyCons(pad.id, true);
        }
        expect(becomes(JoyCons::Joined, 1), "and joins it");
    }
    std::this_thread::sleep_for(300ms);
    seen.clear();
    right.press(BTN_EAST, 1);
    expect(pressedBy(Button::A), "with the left half gone, the right one plays sideways again");
    right.press(BTN_EAST, 0);
}

int main() try {
    if (::access("/dev/uinput", W_OK) != 0) {
        std::printf("pads: skipped, /dev/uinput is not writable\n");
        return 77;
    }
    const InputDir inputs{"shell"};
    // Reads the fakes, which carry the virtual pad mark; the directory holds no virtual pad.
    EvdevPads pads{inputs.path(), std::nullopt, OwnVirtualPads::Read};
    std::vector<Event> seen;

    {
        const FakePad leftAlone{"opensu left-alone pad", 0x045e, 0x0b12,
                                EvdevDevice::leftAlonePhys};
        expect(!EvdevDevice::openPad(leftAlone.node(), OwnVirtualPads::Read),
               "a pad marked left alone is never read");
    }

    // Connected after the reader started, as a pad switched on mid-session is.
    std::optional<FakePad> physical{std::in_place, "opensu test pad", 0x054c, 0x0ce6};
    const fs::path testLink = inputs.add(physical->node());
    expect(collect(pads, seen,
                   [&] {
                       return has(seen, Event::Kind::Connected, "opensu test pad");
                   }),
           "a pad connected later is picked up");
    physical->send({{EV_KEY, BTN_SOUTH, 1}});
    expect(collect(pads, seen,
                   [&] {
                       return pressed(seen, Button::A);
                   }),
           "its presses are read");
    physical->send({{EV_KEY, BTN_SOUTH, 0}});

    std::string testId;
    for (const Event& event : seen) {
        if (event.kind == Event::Kind::Connected && event.device == "opensu test pad") {
            testId = event.source;
        }
    }
    expect(testId == testLink.string(), "a connection names the pad's node");
    const auto listed = pads.connected();
    const auto mine = std::ranges::find(listed, testId, &PadInfo::id);
    expect(mine != listed.end() && mine->name == "opensu test pad", "connected() lists the pad");
    expect(std::ranges::any_of(seen,
                               [&](const Event& event) {
                                   return event.kind == Event::Kind::Button &&
                                          event.button == Button::A && event.source == testId;
                               }),
           "a button event names the pad that pressed it");
    {
        const FakePad second{"opensu second pad", 0x054c, 0x0ce6};
        inputs.add(second.node());
        expect(collect(pads, seen,
                       [&] {
                           return has(seen, Event::Kind::Connected, "opensu second pad");
                       }),
               "a second pad is picked up");
        const auto both = pads.connected();
        const auto first = std::ranges::find(both, testId, &PadInfo::id);
        const auto later =
            std::ranges::find(both, std::string{"opensu second pad"}, &PadInfo::name);
        expect(first != both.end() && later != both.end() && first < later,
               "pads are listed in the order they connected");
    }
    expect(collect(pads, seen,
                   [&] {
                       return has(seen, Event::Kind::Disconnected, "opensu second pad");
                   }),
           "the second pad leaves");
    expect(std::ranges::none_of(pads.connected(),
                                [](const PadInfo& info) {
                                    return info.name == "opensu second pad";
                                }),
           "a pad that left is no longer listed");

    {
        const FakePad steamVirtual{"Steam Virtual Gamepad", 0x28de, 0x11ff};
        inputs.add(steamVirtual.node());
        std::this_thread::sleep_for(200ms);
        for (const Event& event : pads.takeEvents()) {
            expect(event.device != "Steam Virtual Gamepad", "Steam's virtual pad is not read");
        }
    }

    // The test pad's motion node, made before the hold as a pad brings it up with its gamepad node.
    const FakeMotion motion{"opensu test pad Motion Sensors"};
    inputs.add(motion.node());
    std::optional<EvdevDevice> motionNode{std::in_place, motion.node()};
    const std::vector<fs::path> fakes{physical->node(), motion.node()};
    const HeldPads held = pads.hold({}, WiiRemoteHold::AsPads, KeptPads::Unseen, PadShown::Xbox);
    expect(!held.environment.empty(), "the game is told to read only the virtual pads");
    expect(pads.gameEnvironment() == held.environment,
           "a session started without a game is told the same");
    const auto names = [&held](std::string_view text) {
        return std::ranges::any_of(held.environment, [text](const std::string& entry) {
            return entry.find(text) != std::string::npos;
        });
    };
    expect(names("EXCEPT=0x045e/0x028e,0x045e/0x0b") == names("PROTON_DISABLE_HIDRAW=0x045e/0x0b"),
           "Proton reads the wireless Xbox pad through SDL, not hidraw");
    expect(held.padGuid == VirtualPad::sdlGuid(VirtualPad::Kind::Xbox360),
           "the game is told the virtual pads' GUID");
    expect(!held.motion, "a DualShock 4 is not said to give an Xbox pad's motion");
    std::vector<EvdevDevice> virtualPads = openAll(ownUinputNodes(fakes));
    expect(!virtualPads.empty(), "holding gives the pad a virtual pad");
    std::optional<EvdevDevice> other{std::in_place, physical->node()};

    std::vector<PadEvent> read;
    physical->send({{EV_KEY, BTN_SOUTH, 1}, {EV_ABS, ABS_X, 255}});
    // The test pad's virtual pad is the one its A reaches.
    std::optional<EvdevDevice> game;
    std::vector<std::vector<PadEvent>> candidateReads(virtualPads.size());
    const auto deadline = std::chrono::steady_clock::now() + patience;
    while (!game && std::chrono::steady_clock::now() < deadline) {
        for (std::size_t i = 0; i < virtualPads.size(); ++i) {
            virtualPads[i].read(candidateReads[i]);
            if (std::ranges::find(candidateReads[i], PadEvent{EV_KEY, BTN_SOUTH, 1}) !=
                candidateReads[i].end()) {
                read = std::move(candidateReads[i]);
                game = std::move(virtualPads[i]);
                break;
            }
        }
        std::this_thread::sleep_for(5ms);
    }
    if (!game) {
        fail("A reaches the game");
    }
    expect(readUntil(*game, {EV_ABS, ABS_X, 32767}, read), "the stick reaches it rescaled");
    std::vector<PadEvent> leaked;
    other->read(leaked);
    expect(leaked.empty(), "nothing else reads a held pad");
    expect(std::ranges::none_of(pads.connected(),
                                [](const PadInfo& info) {
                                    return info.name == "opensu test pad Motion Sensors";
                                }),
           "a motion node is no pad");
    // EVIOCGRAB fails with EBUSY while another reader holds the grab.
    expect(motionNode->grab() == EvdevDevice::Grab::Held,
           "holding the pads leaves the motion node ungrabbed");
    motionNode->ungrab();
    std::vector<PadEvent> tilted;
    motion.tilt(1200);
    expect(readUntil(*motionNode, {EV_ABS, ABS_RX, 1200}, tilted),
           "and its motion reaches a game's reader while the pads are held");

    {
        // A game process reading pads, as opensu-retro does: the virtual pad is its
        // controller.
        const InputDir gameInputs{"game"};
        for (const fs::path& node : ownUinputNodes(fakes)) {
            fs::create_symlink(node, gameInputs.path() / node.filename());
        }
        EvdevPads reader{gameInputs.path(), std::nullopt, OwnVirtualPads::Read};
        std::vector<Event> heard;
        const std::string virtualName{VirtualPad::name};
        expect(collect(reader, heard,
                       [&] {
                           return has(heard, Event::Kind::Connected, virtualName);
                       }),
               "a game's reader takes the virtual pad");
        physical->send({{EV_KEY, BTN_WEST, 1}});
        expect(collect(reader, heard,
                       [&] {
                           return pressed(heard, Button::X);
                       }),
               "it reads the held pad's Square, its west button, as X through the virtual pad");
        const auto readerPads = reader.connected();
        for (const Event& event : heard) {
            if (event.kind == Event::Kind::Button) {
                const auto from = std::ranges::find(readerPads, event.source, &PadInfo::id);
                expect(from != readerPads.end() && from->name == virtualName,
                       "only the virtual pad moves while the real one is held");
            }
        }
        read.clear();
        expect(readUntil(*game, {EV_KEY, BTN_X, 1}, read),
               "reading takes nothing from the game, which gets xpad's X");
        physical->send({{EV_KEY, BTN_WEST, 0}});
        expect(readUntil(*game, {EV_KEY, BTN_X, 0}, read), "the release reaches the game too");
    }

    seen.clear();
    physical->send({{EV_KEY, BTN_MODE, 1}});
    expect(collect(pads, seen,
                   [&] {
                       return pressed(seen, Button::Guide);
                   }),
           "Guide is reported to opensu");
    read.clear();
    game->read(read);
    for (const PadEvent& event : read) {
        expect(event.code != BTN_MODE || event.type != EV_KEY, "Guide never reaches the game");
    }

    pads.setBlocked(true);
    read.clear();
    expect(readUntil(*game, {EV_KEY, BTN_SOUTH, 0}, read), "blocking releases A");
    expect(readUntil(*game, {EV_ABS, ABS_X, 0}, read), "and centres the stick");
    seen.clear();
    physical->send({{EV_KEY, BTN_EAST, 1}});
    expect(collect(pads, seen,
                   [&] {
                       return pressed(seen, Button::B);
                   }),
           "opensu still sees B");
    read.clear();
    game->read(read);
    for (const PadEvent& event : read) {
        expect(event.type == EV_SYN, "nothing reaches the game while blocked");
    }

    // The resume is one write, so it is read whole.
    pads.setBlocked(false);
    expect(readUntil(*game, {EV_ABS, ABS_X, 32767}, read), "unblocking restores the stick");
    for (const PadEvent& event : read) {
        expect(event.type != EV_KEY, "B, pressed while blocked, stays up");
    }

    // Chords: Guide + A and L2 + X are bound, so none of their buttons reach the game.
    physical->send({{EV_KEY, BTN_SOUTH, 0}, {EV_KEY, BTN_EAST, 0}, {EV_KEY, BTN_MODE, 0}});
    pads.setChords(ChordTriggers{{Chord{Button::Guide, Button::A}, Chord{Button::L2, Button::X}},
                                 std::chrono::seconds{5}});
    physical->send({{EV_KEY, BTN_MODE, 1}, {EV_KEY, BTN_SOUTH, 1}});
    physical->send({{EV_KEY, BTN_SOUTH, 0}, {EV_KEY, BTN_MODE, 0}});
    physical->send({{EV_KEY, BTN_TL2, 1}, {EV_KEY, BTN_WEST, 1}});
    physical->send({{EV_KEY, BTN_WEST, 0}, {EV_KEY, BTN_TL2, 0}});
    physical->send({{EV_KEY, BTN_NORTH, 1}});
    read.clear();
    expect(readUntil(*game, {EV_KEY, BTN_Y, 1}, read), "a plain press after the chords arrives");
    for (const PadEvent& event : read) {
        expect(!(event.type == EV_KEY && event.code == BTN_SOUTH && event.value == 1),
               "Guide + A sends no A to the game");
        expect(!(event.type == EV_KEY && event.code == BTN_X && event.value == 1),
               "L2 + X sends no X");
        expect(!(event.type == EV_ABS && event.code == ABS_Z && event.value != 0), "and no L2");
    }
    physical->send({{EV_KEY, BTN_NORTH, 0}});
    physical->send({{EV_KEY, BTN_TL2, 1}});
    physical->send({{EV_KEY, BTN_TL2, 0}});
    read.clear();
    expect(readUntil(*game, {EV_ABS, ABS_Z, 255}, read) &&
               readUntil(*game, {EV_ABS, ABS_Z, 0}, read),
           "an L2 tap with no chord reaches the game on its release");
    pads.setChords({});

    // Another window in front of the game: the pad is everyone's, the game's pad rests.
    pads.claim(Claim::Away);
    read.clear();
    expect(readUntil(*game, {EV_ABS, ABS_X, 0}, read), "away, the game's stick centres");
    seen.clear();
    leaked.clear();
    physical->send({{EV_KEY, BTN_NORTH, 1}});
    expect(readUntil(*other, {EV_KEY, BTN_NORTH, 1}, leaked), "the focused window reads the pad");
    expect(collect(pads, seen,
                   [&] {
                       return pressed(seen, Button::Y);
                   }),
           "and opensu still hears it");
    read.clear();
    game->read(read);
    expect(std::ranges::find(read, PadEvent{EV_KEY, BTN_Y, 1}) == read.end(), "the game does not");
    physical->send({{EV_KEY, BTN_NORTH, 0}});
    expect(readUntil(*other, {EV_KEY, BTN_NORTH, 0}, leaked), "the release reaches it too");
    pads.claim(Claim::Game);
    read.clear();
    expect(readUntil(*game, {EV_ABS, ABS_X, 32767}, read), "back in front, the game has the stick");
    physical->send({{EV_KEY, BTN_NORTH, 1}});
    expect(readUntil(*game, {EV_KEY, BTN_Y, 1}, read), "and the presses");
    leaked.clear();
    other->read(leaked);
    expect(leaked.empty(), "which nothing else reads");
    physical->send({{EV_KEY, BTN_NORTH, 0}});

    pads.release(Claim::Free);
    physical->send({{EV_KEY, BTN_NORTH, 1}});
    leaked.clear();
    expect(readUntil(*other, {EV_KEY, BTN_NORTH, 1}, leaked), "a released pad reaches others");
    physical->send({{EV_KEY, BTN_NORTH, 0}});
    expect(other->grab() == EvdevDevice::Grab::Held, "a free pad is no one's");
    other->ungrab();

    // The shell's claim: opensu reads the pad and nothing else does, Guide above all.
    pads.claim(Claim::Shell);
    expect(other->grab() == EvdevDevice::Grab::Elsewhere,
           "a shell-held pad cannot be grabbed by another reader");
    leaked.clear();
    other->read(leaked);
    seen.clear();
    physical->send({{EV_KEY, BTN_MODE, 1}});
    expect(collect(pads, seen,
                   [&] {
                       return pressed(seen, Button::Guide);
                   }),
           "the shell hears Guide");
    physical->send({{EV_KEY, BTN_MODE, 0}});
    std::this_thread::sleep_for(50ms);
    leaked.clear();
    other->read(leaked);
    expect(leaked.empty(), "and nothing else does");
    pads.claim(Claim::Free);
    physical->send({{EV_KEY, BTN_MODE, 1}});
    expect(readUntil(*other, {EV_KEY, BTN_MODE, 1}, leaked), "a freed pad reaches others again");
    physical->send({{EV_KEY, BTN_MODE, 0}});

    // The game's mapping: A reaches the virtual pad as B, the shell still hears A.
    expect(!pads.hold(ForwardMap{{{Button::A, {Button::B}}}, {}}, WiiRemoteHold::AsPads,
                      KeptPads::Unseen, PadShown::Xbox)
                .environment.empty(),
           "the pads are held with a mapping");
    std::vector<EvdevDevice> mappedPads = openAll(ownUinputNodes(fakes));
    expect(!mappedPads.empty(), "the mapped hold gives the pad a virtual pad");
    seen.clear();
    physical->send({{EV_KEY, BTN_SOUTH, 1}});
    std::vector<std::vector<PadEvent>> mappedReads(mappedPads.size());
    bool remapped = false;
    const auto mappedDeadline = std::chrono::steady_clock::now() + patience;
    while (!remapped && std::chrono::steady_clock::now() < mappedDeadline) {
        for (std::size_t i = 0; i < mappedPads.size(); ++i) {
            mappedPads[i].read(mappedReads[i]);
            remapped =
                remapped || std::ranges::find(mappedReads[i], PadEvent{EV_KEY, BTN_EAST, 1}) !=
                                mappedReads[i].end();
        }
        std::this_thread::sleep_for(5ms);
    }
    expect(remapped, "a remapped A reaches the virtual pad as B");
    for (const auto& reads : mappedReads) {
        expect(std::ranges::find(reads, PadEvent{EV_KEY, BTN_SOUTH, 1}) == reads.end(),
               "and never as A");
    }
    expect(collect(pads, seen,
                   [&] {
                       return pressed(seen, Button::A);
                   }),
           "while opensu hears A");
    physical->send({{EV_KEY, BTN_SOUTH, 0}});
    pads.release(Claim::Free);

    seen.clear();
    physical.reset();
    expect(collect(pads, seen,
                   [&] {
                       return has(seen, Event::Kind::Disconnected, "opensu test pad");
                   }),
           "a pad that leaves is reported");
    expect(std::ranges::none_of(pads.connected(),
                                [&](const PadInfo& info) {
                                    return info.id == testId;
                                }),
           "and no longer listed");

    {
        // A Bluetooth Wii Remote alone is a pad held sideways: 2 is A, the d-pad's up is Left.
        const FakeWiiRemote remote;
        inputs.add(remote.node());
        seen.clear();
        expect(collect(pads, seen,
                       [&] {
                           return has(seen, Event::Kind::Connected, "Nintendo Wii Remote");
                       }),
               "a Wii Remote is a pad");
        remote.press(BTN_2, 1);
        remote.press(KEY_UP, 1);
        expect(collect(pads, seen,
                       [&] {
                           return pressed(seen, Button::A) && pressed(seen, Button::Left);
                       }),
               "held sideways, its 2 is A and its d-pad turned");
        remote.press(BTN_2, 0);
        remote.press(KEY_UP, 0);

        // Its camera is part of it: where it points comes from the remote's own node.
        const FakeWiiCamera camera;
        inputs.add(camera.node());
        std::string remoteId;
        for (const Event& event : seen) {
            if (event.kind == Event::Kind::Connected && event.device == "Nintendo Wii Remote") {
                remoteId = event.source;
            }
        }
        const auto points = [&] {
            return std::ranges::any_of(seen, [&](const Event& event) {
                return event.kind == Event::Kind::Pointer && event.onScreen &&
                       event.source == remoteId && event.x > 0.7f;
            });
        };
        // The camera is opened a moment after it appears; the kernel drops a repeated value.
        const auto deadline = std::chrono::steady_clock::now() + patience;
        for (std::int32_t step = 0; !points() && std::chrono::steady_clock::now() < deadline;
             ++step) {
            camera.see(200 + (step % 2), 300, 384);
            std::this_thread::sleep_for(20ms);
            for (Event& event : pads.takeEvents()) {
                seen.push_back(std::move(event));
            }
        }
        expect(points(), "the remote's camera says it points right of centre");
        const auto pointerButton = [&](bool down) {
            return std::ranges::any_of(seen, [&](const Event& event) {
                return event.kind == Event::Kind::PointerButton && event.pressed == down &&
                       event.source == remoteId;
            });
        };
        remote.press(BTN_A, 1);
        expect(collect(pads, seen,
                       [&] {
                           return pointerButton(true);
                       }),
               "its A while it points is the pointer's button");
        remote.press(BTN_A, 0);
        expect(collect(pads, seen,
                       [&] {
                           return pointerButton(false);
                       }),
               "and is let go");
        expect(!pressed(seen, Button::X), "and not the pad's X");
        expect(std::ranges::none_of(pads.connected(),
                                    [](const PadInfo& info) {
                                        return info.name == "Nintendo Wii Remote IR";
                                    }),
               "and is no pad of its own");

        {
            // A Classic Controller plugged in is read as the pad, its buttons by place: B is A.
            const FakeWiiClassic classic;
            inputs.add(classic.node());
            seen.clear();
            const auto classicDeadline = std::chrono::steady_clock::now() + patience;
            while (!pressed(seen, Button::A) &&
                   std::chrono::steady_clock::now() < classicDeadline) {
                classic.press(BTN_B, 1);
                classic.press(BTN_B, 0);
                std::this_thread::sleep_for(20ms);
                for (Event& event : pads.takeEvents()) {
                    seen.push_back(std::move(event));
                }
            }
            expect(pressed(seen, Button::A), "the Classic Controller's B is A");
            seen.clear();
            remote.press(BTN_2, 1);
            std::this_thread::sleep_for(100ms);
            for (Event& event : pads.takeEvents()) {
                seen.push_back(std::move(event));
            }
            expect(!pressed(seen, Button::A), "and the remote hanging off it is not read");
            remote.press(BTN_2, 0);
        }

        // A game that plays the real remotes itself gets them: openSU closes every part.
        seen.clear();
        static_cast<void>(pads.hold({}, WiiRemoteHold::ToGame, KeptPads::Unseen, PadShown::Xbox));
        expect(collect(pads, seen,
                       [&] {
                           return has(seen, Event::Kind::Disconnected, "Nintendo Wii Remote");
                       }),
               "a Wii game on real remotes has them let go");
        expect(opened(remote.node()) == 0 && opened(camera.node()) == 0,
               "and " OPENSU_DISPLAY_NAME " holds none of their nodes");
        {
            // A part plugged in meanwhile is told from sysfs and never opened.
            const FakeWiiClassic late;
            inputs.add(late.node());
            // Each claim waits for a pass of the reader; the second starts after the pass that
            // took the link's notice.
            pads.claim(Claim::Game);
            pads.claim(Claim::Game);
            expect(opened(late.node()) == 0, "a part plugged in during the game is not opened");
        }
        seen.clear();
        pads.release(Claim::Free);
        expect(collect(pads, seen,
                       [&] {
                           return has(seen, Event::Kind::Connected, "Nintendo Wii Remote");
                       }),
               "the game over, the remote is a pad again");
        expect(collect(pads, seen,
                       [&] {
                           return opened(remote.node()) == 1 && opened(camera.node()) == 1;
                       }),
               "with its camera");
    }

    {
        // A DolphinBar slot's remote is a pad, sideways as a Bluetooth one is: 2 is A.
        const FakeBar bar{"slot"};
        const InputDir none{"bar"};
        EvdevPads barPads{none.path(), bar.places(), OwnVirtualPads::Read};
        FakeBarRemote remote{bar.far(), FakeBarRemote::Link::Terminal};
        std::vector<Event> heard;
        const auto serveUntil = [&](const std::function<bool()>& done) {
            const auto deadline = std::chrono::steady_clock::now() + patience;
            while (std::chrono::steady_clock::now() < deadline) {
                remote.serve();
                for (Event& event : barPads.takeEvents()) {
                    heard.push_back(std::move(event));
                }
                if (done()) {
                    return true;
                }
                std::this_thread::sleep_for(10ms);
            }
            return false;
        };
        const std::string slotId = bar.slotNode().string();
        const auto came = [&] {
            return std::ranges::any_of(heard, [&](const Event& event) {
                return event.kind == Event::Kind::Connected && event.source == slotId;
            });
        };
        expect(serveUntil(came), "the remote answering in the slot is a pad");
        expect(serveUntil([&] {
                   return remote.lights() == 0x10 && remote.mode() == 0x30;
               }),
               "its player light is lit and its buttons asked for");
        remote.report(0x00, 0x01);
        expect(serveUntil([&] {
                   return pressed(heard, Button::A);
               }),
               "its 2 is A");
        remote.report(0x00, 0x00);

        // Its Classic Controller is read as the pad: X is Y.
        remote.plug(FakeBarRemote::Extension::Classic);
        expect(serveUntil([&] {
                   return remote.mode() == 0x32;
               }),
               "a Classic Controller plugged into it is set up");
        std::array<std::uint8_t, 6> bytes = FakeBarRemote::classicIdle();
        bytes[5] = static_cast<std::uint8_t>(bytes[5] & ~0x08U);
        remote.report(0x00, 0x00, bytes);
        expect(serveUntil([&] {
                   return pressed(heard, Button::Y);
               }),
               "the Classic's X is Y");
        remote.report(0x00, 0x00, FakeBarRemote::classicIdle());

        // Left to a Wii game: the slot is closed, and opened again after.
        heard.clear();
        static_cast<void>(
            barPads.hold({}, WiiRemoteHold::ToGame, KeptPads::Unseen, PadShown::Xbox));
        expect(serveUntil([&] {
                   return has(heard, Event::Kind::Disconnected, "Nintendo Wii Remote");
               }),
               "the slot's remote is let go for a Wii game");
        expect(opened(bar.terminal()) == 1, "and the slot's node closed, the test's own end left");
        heard.clear();
        barPads.release(Claim::Free);
        expect(serveUntil(came), "the game over, the slot's remote is a pad again");
    }

    {
        // A pad another reader holds alone, as InputPlumber holds a handheld's own pad.
        const InputDir heldInputs{"held"};
        EvdevPads heldPads{heldInputs.path(), std::nullopt, OwnVirtualPads::Read};
        const FakePad taken{"opensu taken pad", 0x045e, 0x028e};
        std::optional<EvdevDevice> owner{std::in_place, taken.node()};
        expect(owner->grab() == EvdevDevice::Grab::Held, "another reader holds the pad");
        heldInputs.add(taken.node());
        std::vector<Event> heard;
        expect(collect(heldPads, heard,
                       [&] {
                           return has(heard, Event::Kind::Connected, "opensu taken pad");
                       }),
               "the pad is listed");
        const std::vector<fs::path> before = ownUinputNodes({});
        const HeldPads given =
            heldPads.hold({}, WiiRemoteHold::AsPads, KeptPads::Unseen, PadShown::Xbox);
        expect(!given.environment.empty(),
               "a pad held elsewhere still lets the game be told to read only the virtual pads");
        expect(ownUinputNodes({}) == before, "and gets no virtual pad");
        heldPads.release(Claim::Free);
    }

    {
        // A real pad with the Xbox 360 id, as the ROG Ally's own pad is.
        const InputDir xboxInputs{"xbox"};
        EvdevPads xboxPads{xboxInputs.path(), std::nullopt, OwnVirtualPads::Read};
        const FakePad ally{"opensu xbox 360 id pad", 0x045e, 0x028e};
        xboxInputs.add(ally.node());
        std::vector<Event> heard;
        expect(collect(xboxPads, heard,
                       [&] {
                           return has(heard, Event::Kind::Connected, "opensu xbox 360 id pad");
                       }),
               "the Xbox 360 id pad is listed");
        const std::vector<fs::path> before = ownUinputNodes({});
        const HeldPads given =
            xboxPads.hold({}, WiiRemoteHold::AsPads, KeptPads::Unseen, PadShown::Xbox);
        const std::string keepOnly = "SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x045e/0x02ea";
        expect(std::ranges::any_of(given.environment,
                                   [&keepOnly](const std::string& entry) {
                                       return entry.starts_with(keepOnly);
                                   }) &&
                   std::ranges::none_of(given.environment,
                                        [](const std::string& entry) {
                                            return entry.find("0x028e") != std::string::npos;
                                        }),
               "the game keeps the Xbox One id, not the real pad's");
        expect(given.padGuid == VirtualPad::sdlGuid(VirtualPad::Kind::XboxOne),
               "and is told its GUID");
        const std::vector<EvdevDevice> made = openAll(ownUinputNodes(before));
        expect(made.size() == 1 && made.front().vendor() == 0x045e &&
                   made.front().product() == 0x02ea,
               "the virtual pad carries the Xbox One id");
        xboxPads.release(Claim::Free);
    }

    {
        // Isolated Steam's kept pads beside a controller here.
        const InputDir keptInputs{"kept"};
        EvdevPads keptPads{keptInputs.path(), std::nullopt, OwnVirtualPads::Read};
        const std::vector<fs::path> before = ownUinputNodes({});
        const fs::path folder = keptInputs.path() / "shown";
        const auto shown = [&folder] {
            std::vector<fs::path> names;
            for (const fs::directory_entry& entry : fs::directory_iterator{folder}) {
                names.push_back(entry.path().filename());
            }
            std::ranges::sort(names);
            return names;
        };
        const std::vector<fs::path> kept =
            keptPads.keepVirtualPads(4, {.folder = folder, .nodes = "/dev/opensu-pads"});
        expect(shown() == std::vector{kept.front().filename()} &&
                   fs::read_symlink(folder / kept.front().filename()) ==
                       "/dev/opensu-pads" / kept.front().filename(),
               "with nobody playing, a sandbox sees the first kept pad alone");
        const std::vector<EvdevDevice> keptMade = openAll(ownUinputNodes(before));
        expect(kept.size() == 4 && keptMade.size() == 4 &&
                   std::ranges::all_of(keptMade,
                                       [](const EvdevDevice& pad) {
                                           return pad.product() == 0x0b12;
                                       }),
               "four kept pads with the Xbox Series id");
        const FakePad player{"opensu kept beside pad", 0x2dc8, 0x6001};
        keptInputs.add(player.node());
        std::vector<Event> heard;
        expect(collect(keptPads, heard,
                       [&] {
                           return has(heard, Event::Kind::Connected, "opensu kept beside pad");
                       }),
               "the pad is listed");
        const std::vector<fs::path> beforeGame = ownUinputNodes({});
        const HeldPads game =
            keptPads.hold({}, WiiRemoteHold::AsPads, KeptPads::Unseen, PadShown::Xbox);
        expect(std::ranges::any_of(game.environment,
                                   [](const std::string& entry) {
                                       return entry.starts_with(
                                                  "SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="
                                                  "0x045e/0x028e") &&
                                              entry.find("0x0b12") == std::string::npos;
                                   }),
               "a game that does not read the kept pads is kept to the made pads' id alone");
        const std::vector<EvdevDevice> gameMade = openAll(ownUinputNodes(beforeGame));
        expect(gameMade.size() == 1 && gameMade.front().product() == 0x028e,
               "and its controller plays a pad of its own");
        expect(keptPads.seatPad() == nullptr, "a guest gets no kept pad it cannot see");
        keptPads.release(Claim::Free);

        const std::vector<fs::path> beforeSteam = ownUinputNodes({});
        const HeldPads steam =
            keptPads.hold({}, WiiRemoteHold::AsPads, KeptPads::Read, PadShown::Xbox);
        expect(steam.padGuid == VirtualPad::sdlGuid(VirtualPad::Kind::XboxSeries),
               "a Steam launch reads the kept pads");
        expect(ownUinputNodes(beforeSteam).empty(), "its controller plays a kept pad");
        expect(shown().size() == 1, "one player is one controller to the sandbox");
        {
            const std::shared_ptr<VirtualPad> guest = keptPads.seatPad();
            expect(guest != nullptr, "and a guest takes a free kept pad");
            expect(guest != nullptr && shown().size() == 2 &&
                       fs::is_symlink(folder / guest->node().filename()),
                   "which the sandbox sees from then on");
        }
        keptPads.release(Claim::Free);
        static_cast<void>(keptPads.hold({}, WiiRemoteHold::AsPads, KeptPads::Read, PadShown::Xbox));
        expect(shown().size() == 1, "the next game does not see the guest who left");
        keptPads.release(Claim::Free);
        static_cast<void>(keptPads.keepVirtualPads(0, {}));
        expect(shown().empty(), "no kept pad, none shown");
    }

    joyConsJoinOrPlaySideways(pads, inputs, seen);
    theServiceServesEveryProgram();
    theServiceDropsALentPadThatLeaves();
    theServiceTakesAPadOnceFree();

    std::printf("pads: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
