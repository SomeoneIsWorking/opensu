// evdev_device — one /dev/input/event node opened for reading, which opensu can grab so
// nothing else receives its events.
#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "pad_source.hpp"
#include "pad_translator.hpp"
#include "wii_remote_layout.hpp"

namespace opensu::gamepad {

/// Who a pad is, read from sysfs without opening it: what the shell knows of a pad opensu-pads
/// serves and the session cannot open.
struct PadIdentity {
    std::filesystem::path node;
    std::string name;
    /// The name a player is shown (`EvdevDevice::shownName`).
    std::string shownName;
    std::string uniq;
    std::uint16_t vendor{};
    std::uint16_t product{};
};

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
    /// The motion sensors at `node` (INPUT_PROP_ACCELEROMETER), not one of openSU's own;
    /// nothing for another device or one this user cannot open.
    [[nodiscard]] static std::optional<EvdevDevice> openMotion(const std::filesystem::path& node);
    [[nodiscard]] static std::optional<EvdevDevice> openPad(const std::filesystem::path& node,
                                                            OwnVirtualPads own);
    /// A handheld's companion keys at `node` (`device::companionKeys`) that carry one of its
    /// buttons (`HandheldButtons::carries`); nothing for another device or one this user cannot
    /// open.
    [[nodiscard]] static std::optional<EvdevDevice>
    openCompanion(const std::filesystem::path& node);
    /// Who the device at `node` is, from sysfs; nothing when it is gone.
    [[nodiscard]] static std::optional<PadIdentity> identityAt(const std::filesystem::path& node);

    /// What a device's phys starts with to be left alone: never grabbed or read, such as another
    /// program's test pad.
    static constexpr std::string_view leftAlonePhys{"opensu/left-alone"};

    /// A controller opensu reads: a gamepad or a part of a Wii Remote, and not a virtual pad
    /// Steam made from one nor a device marked `leftAlonePhys`; openSU's own virtual pads
    /// count only when `own` reads them.
    [[nodiscard]] bool isPad(OwnVirtualPads own) const;
    /// A pad opensu-pads serves: a gamepad `isPad(own)` takes, not a Wii Remote's part nor one of
    /// the service's own pads.
    [[nodiscard]] bool servable(OwnVirtualPads own) const;
    /// Whether the event or joystick node `node` belongs to a pad opensu-pads serves
    /// (`servable`), which udev keeps the session's programs from (`opensu-pads --udev`).
    [[nodiscard]] static bool servedAt(const std::filesystem::path& node);

    [[nodiscard]] int fd() const {
        return fd_;
    }
    [[nodiscard]] const std::filesystem::path& node() const {
        return node_;
    }
    [[nodiscard]] const std::string& name() const {
        return name_;
    }
    /// The name the player knows it by: InputPlumber's pad for a handheld's own controls takes
    /// the handheld's name, any other its own.
    [[nodiscard]] const std::string& shownName() const {
        return shownName_;
    }
    [[nodiscard]] const std::string& phys() const {
        return phys_;
    }
    /// The device's unique id (a Bluetooth pad's address), or empty when it has none.
    [[nodiscard]] const std::string& uniq() const {
        return uniq_;
    }
    [[nodiscard]] const PadCapabilities& capabilities() const {
        return capabilities_;
    }
    [[nodiscard]] std::uint16_t vendor() const noexcept {
        return vendor_;
    }
    [[nodiscard]] std::uint16_t product() const noexcept {
        return product_;
    }
    /// Whether it reports motion (INPUT_PROP_ACCELEROMETER) rather than controls.
    [[nodiscard]] bool isMotion() const noexcept {
        return motion_;
    }
    /// Axis `code`'s units per unit of what it measures (per g, per degree a second), or 0.
    [[nodiscard]] std::int32_t resolution(std::uint16_t code) const;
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

    enum class Grab : std::uint8_t {
        /// opensu is the device's only reader.
        Held,
        /// Another reader holds it alone (InputPlumber holds a handheld's own pad it presents
        /// again), so nothing else reads it either.
        Elsewhere,
        Failed,
    };
    /// Makes opensu the device's only reader.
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
    std::string shownName_;
    std::string phys_;
    std::string uniq_;
    std::uint16_t vendor_{0};
    std::uint16_t product_{0};
    std::filesystem::path parent_;
    PadCapabilities capabilities_;
    bool motion_{false};
    std::map<std::uint16_t, std::int32_t> resolutions_;
};

} // namespace opensu::gamepad
