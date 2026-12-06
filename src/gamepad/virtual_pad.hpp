// virtual_pad — the gamepad a game reads in place of the grabbed physical pad: a uinput pad with
// the Xbox 360 pad's identity and layout, or, for a pad with motion sensors, a DualShock 4 made
// through uhid that carries the pad's motion as well. Each takes the game's rumble: the Xbox 360
// pad answers uinput's effect uploads itself, the DualShock 4 reads its driver's output reports.
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "dualshock4_report.hpp"
#include "pad_rumble.hpp"
#include "pad_translator.hpp"

namespace paintedwall::gamepad {

class UhidDevice;

class VirtualPad {
  public:
    /// What a game sees: hid-playstation binds a DualShock 4 and makes its pad and motion nodes,
    /// which SDL pairs by their shared address.
    enum class Kind : std::uint8_t { Xbox360, DualShock4, DualShock4V2 };
    /// A vendor and product id.
    struct UsbId {
        std::uint16_t vendor{};
        std::uint16_t product{};

        bool operator==(const UsbId&) const = default;
    };

    /// What marks Painted Wall's own virtual pads, so they are never grabbed or read as a
    /// controller; named before the rename, since the name makes the SDL GUID Steam and emulators
    /// know them by.
    static constexpr std::string_view phys{"opensu/virtual-pad"};
    static constexpr std::string_view name{"opensu virtual pad"};
    /// The DualShock 4's name, which every node hid-playstation makes for it starts with; those
    /// nodes have no phys.
    static constexpr std::string_view dualShock4Name{"opensu virtual DualShock 4"};

    /// Whether the input device named `deviceName` with `devicePhys` is one of Painted Wall's own.
    [[nodiscard]] static bool isOwn(std::string_view deviceName, std::string_view devicePhys);
    /// Xbox 360 wired: the identity every game and SDL's mapping database knows.
    static constexpr std::uint16_t vendor{0x045e};
    static constexpr std::uint16_t product{0x028e};
    static constexpr std::uint16_t version{0x0110};
    /// BUS_USB.
    static constexpr std::uint16_t bus{0x03};

    /// The GUID SDL gives every Xbox 360 virtual pad, which a game's controller binding names.
    [[nodiscard]] static std::string sdlGuid();

    [[nodiscard]] static UsbId idOf(Kind kind);
    /// The DualShock 4 kind no pad in `connected` shares an id with, so a game told to see only
    /// the virtual pads sees no real one; nothing when both are taken.
    [[nodiscard]] static std::optional<Kind> dualShock4Beside(const std::vector<UsbId>& connected);

    /// Its keys and axes, as a pad that reads like it.
    [[nodiscard]] static PadCapabilities capabilities();

    /// Creates the device and returns once its node is open to this user, as it is to a game;
    /// throws std::system_error when uinput or uhid is unavailable.
    explicit VirtualPad(Kind kind = Kind::Xbox360);
    VirtualPad(const VirtualPad&) = delete;
    VirtualPad& operator=(const VirtualPad&) = delete;
    ~VirtualPad();

    [[nodiscard]] Kind kind() const noexcept {
        return kind_;
    }

    /// Writes the events as the pad's input.
    void write(const std::vector<PadEvent>& events);
    /// Gives a DualShock 4 the pad's motion now; an Xbox 360 pad has none.
    void move(const Motion& motion);

    /// Readable when the game has asked something of the motors; then `takeRumble`.
    [[nodiscard]] int rumbleFd() const noexcept;
    /// Answers what the game asked of the motors since the last call; the motors' newest state when
    /// it changed. The thread that polls `rumbleFd` only.
    [[nodiscard]] std::optional<Rumble> takeRumble();

    /// Its evdev node, `/dev/input/event21`; empty when uinput did not say.
    [[nodiscard]] const std::filesystem::path& node() const noexcept {
        return node_;
    }

  private:
    /// Finds the new node and waits for udev to grant access to it; a game that enumerates
    /// before then cannot open it.
    void awaitAccess();
    void makeXbox360();
    void makeDualShock4();
    /// Waits for hid-playstation's pad node for the address `uniq`, open to this user.
    void awaitDualShock4(const std::string& uniq);

    /// Takes the DualShock 4 driver's output report, on uhid's thread.
    void reported(std::span<const std::uint8_t> output);

    Kind kind_;
    int fd_{-1};
    RumbleEffects effects_;
    /// The DualShock 4's motors as its driver last set them, and what wakes `rumbleFd`.
    std::mutex reportedMutex_;
    std::optional<Rumble> reported_;
    int reportedWake_{-1};
    /// Ended first: its thread calls `reported`.
    std::unique_ptr<UhidDevice> uhid_;
    DualShock4Report report_;
    std::filesystem::path node_;
};

} // namespace paintedwall::gamepad
