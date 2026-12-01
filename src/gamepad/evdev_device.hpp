// evdev_device — one /dev/input/event node opened for reading, which paintedwall can grab so
// nothing else receives its events.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "pad_source.hpp"
#include "pad_translator.hpp"
#include "wii_remote_layout.hpp"

namespace paintedwall::gamepad {

class EvdevDevice {
  public:
    /// Opens the node non-blocking; throws std::system_error when it cannot.
    explicit EvdevDevice(const std::filesystem::path& node);
    EvdevDevice(EvdevDevice&& other) noexcept;
    EvdevDevice& operator=(EvdevDevice&& other) noexcept;
    EvdevDevice(const EvdevDevice&) = delete;
    EvdevDevice& operator=(const EvdevDevice&) = delete;
    /// Closing the node also releases a grab.
    ~EvdevDevice();

    /// The node opened, if it is a pad this user can read.
    [[nodiscard]] static std::optional<EvdevDevice> openPad(const std::filesystem::path& node,
                                                            OwnVirtualPads own);

    /// A controller paintedwall reads: a gamepad or a part of a Wii Remote, and not a virtual pad
    /// Steam made from one; Painted Wall's own virtual pads count only when `own` reads them.
    [[nodiscard]] bool isPad(OwnVirtualPads own) const;

    [[nodiscard]] int fd() const {
        return fd_;
    }
    [[nodiscard]] const std::filesystem::path& node() const {
        return node_;
    }
    [[nodiscard]] const std::string& name() const {
        return name_;
    }
    [[nodiscard]] const std::string& phys() const {
        return phys_;
    }
    /// The device's unique id (a Bluetooth pad's address), or empty when it has none.
    [[nodiscard]] const std::string& uniq() const {
        return uniq_;
    }
    /// Whether it has the Xbox 360 pad's identity, as xpad and the handheld daemons' pads do.
    [[nodiscard]] bool xbox360() const;
    [[nodiscard]] const PadCapabilities& capabilities() const {
        return capabilities_;
    }
    /// The part of a Wii Remote this is (hid-wiimote's devices); nothing for another device.
    [[nodiscard]] std::optional<WiiRemotePart> wiiRemotePart() const;
    /// The part of a Wii Remote `node` is, from sysfs without opening it: opening one turns its
    /// camera on or changes the remote's report mode.
    [[nodiscard]] static std::optional<WiiRemotePart>
    wiiRemotePartAt(const std::filesystem::path& node);
    /// What a Wii Remote's parts share: the device the kernel made this input device for
    /// (`/sys/class/input/<node>/device/device`, resolved), or for a uinput device, which has
    /// none, its phys; empty when there is neither.
    [[nodiscard]] const std::filesystem::path& parent() const {
        return parent_;
    }

    enum class Grab {
        /// paintedwall is the device's only reader.
        Held,
        /// Another reader holds it alone (InputPlumber holds a handheld's own pad it presents
        /// again), so nothing else reads it either.
        Elsewhere,
        Failed,
    };
    /// Makes paintedwall the device's only reader.
    [[nodiscard]] Grab grab();
    /// Lets every reader see the device again.
    void ungrab();

    /// The device's present keys and axes, as events.
    [[nodiscard]] std::vector<PadEvent> state() const;

    /// Appends every event waiting. False once the device is gone.
    bool read(std::vector<PadEvent>& out);

  private:
    int fd_{-1};
    std::filesystem::path node_;
    std::string name_;
    std::string phys_;
    std::string uniq_;
    std::uint16_t vendor_{0};
    std::uint16_t product_{0};
    std::filesystem::path parent_;
    PadCapabilities capabilities_;
};

} // namespace paintedwall::gamepad
