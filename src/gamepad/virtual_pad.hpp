// virtual_pad — the gamepad a game reads in place of the grabbed physical pad: a uinput pad with
// an Xbox pad's identity and the Xbox 360 pad's layout, or, for a game shown a PlayStation pad, a
// DualShock 4 made through uhid that carries the pad's motion as well. An Xbox pad carries motion
// as a motion node beside it with the pad's unique id, which SDL pairs with it. The uinput pad's
// needs a kernel whose uinput sets a unique id (UI_SET_UNIQ, opensu-os's); on any other the
// wireless Xbox kinds, a Bluetooth pad and its motion node made through uhid, carry it. Each kind
// comes in more than one id, so the virtual pads can take one no real pad carries and a game told
// to keep only theirs sees no real one. Each takes the game's rumble: the uinput pad answers
// uinput's effect uploads itself, the uhid ones read their driver's output reports.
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
#include "xbox_report.hpp"

namespace opensu::gamepad {

class UhidDevice;

class VirtualPad {
  public:
    /// What a game sees: hid-playstation binds a DualShock 4 and makes its pad and motion nodes,
    /// which SDL pairs by their shared address.
    /// The first three Xbox kinds are one uinput pad under three ids; the wireless ones carry
    /// motion on every kernel, with the button numbers and axes Bluetooth pads have.
    /// opensu-pads and the shell hand each other these numbers.
    enum class Kind : std::uint8_t {
        Xbox360,
        XboxOne,
        XboxSeries,
        DualShock4,
        DualShock4V2,
        XboxSeriesWireless,
        XboxOneWireless,
    };
    /// A vendor and product id.
    struct UsbId {
        std::uint16_t vendor{};
        std::uint16_t product{};

        bool operator==(const UsbId&) const = default;
    };

    /// What marks openSU's own virtual pads, so they are never grabbed or read as a
    /// controller; named before the rename, since the name makes the SDL GUID Steam and emulators
    /// know them by.
    static constexpr std::string_view phys{"opensu/virtual-pad"};
    static constexpr std::string_view name{"opensu virtual pad"};
    /// The DualShock 4's name, which every node hid-playstation makes for it starts with; those
    /// nodes have no phys.
    static constexpr std::string_view dualShock4Name{"opensu virtual DualShock 4"};

    /// Whether the input device named `deviceName` with `devicePhys` is one of openSU's own.
    [[nodiscard]] static bool isOwn(std::string_view deviceName, std::string_view devicePhys);

    /// opensu-pads' pads, which every program reads: the phys is this followed by the file name
    /// of the physical node each stands for ("opensu/pads/event10"), which their DualShock 4's
    /// nodes carry too.
    static constexpr std::string_view servicePhys{"opensu/pads/"};
    static constexpr std::string_view serviceName{"openSU pad"};
    static constexpr std::string_view serviceDualShock4Name{"openSU pad DualShock 4"};
    /// What an Xbox pad's motion node's name adds to the pad's.
    static constexpr std::string_view motionSuffix{" Motion Sensors"};
    /// The file name of the physical node the service pad with `devicePhys` stands for; empty for
    /// any other device.
    [[nodiscard]] static std::string_view servedNode(std::string_view devicePhys);
    static constexpr std::uint16_t version{0x0110};
    /// BUS_USB.
    static constexpr std::uint16_t bus{0x03};
    /// The wireless Xbox pads': BUS_BLUETOOTH and the firmware SDL's mappings know.
    static constexpr std::uint16_t wirelessBus{0x05};
    static constexpr std::uint16_t wirelessVersion{0x0509};

    /// The GUID SDL gives a virtual pad of Xbox kind `kind`, which a game's controller binding
    /// names.
    [[nodiscard]] static std::string sdlGuid(Kind kind);

    /// Wired Xbox 360, Xbox One S and Xbox Series pads, ids every game and SDL's mapping database
    /// know, and the DualShock 4's two.
    [[nodiscard]] static UsbId idOf(Kind kind);
    /// A game draws Xbox buttons for it.
    [[nodiscard]] static bool isXbox(Kind kind) noexcept;
    /// One of the wireless Xbox kinds.
    [[nodiscard]] static bool isWireless(Kind kind) noexcept;
    /// The Xbox kind no pad in `connected` shares an id with, so a game told to see only the
    /// virtual pads sees no real one; nothing when all three are taken.
    [[nodiscard]] static std::optional<Kind> xboxBeside(const std::vector<UsbId>& connected);
    /// The Xbox kind for the pads kept for Isolated Steam's sandbox: the last free one, so neither
    /// a pad in `connected` nor the pads made beside them (`xboxBeside`) share its id and a game
    /// told to see only theirs never sees an idle kept pad; nothing when fewer than two are free.
    [[nodiscard]] static std::optional<Kind> keptBeside(const std::vector<UsbId>& connected);
    /// The DualShock 4 kind no pad in `connected` shares an id with; nothing when both are taken.
    [[nodiscard]] static std::optional<Kind> dualShock4Beside(const std::vector<UsbId>& connected);
    /// The wireless Xbox kind no pad in `connected` shares an id with; nothing when both are taken.
    [[nodiscard]] static std::optional<Kind>
    wirelessXboxBeside(const std::vector<UsbId>& connected);

    /// Its keys and axes, as a pad that reads like it.
    [[nodiscard]] static PadCapabilities capabilities();

    /// Creates the device and returns once its node is open to this user, as it is to a game;
    /// throws std::system_error when uinput or uhid is unavailable. `serves` names the physical
    /// node of a service pad (`servicePhys`), whose Xbox pad has the back buttons too; empty makes
    /// the shell's own. A uinput Xbox pad with `motion` has a motion node of its own, paired with
    /// it by their shared unique id; it throws when uinput cannot set one. The other kinds always
    /// carry motion.
    explicit VirtualPad(Kind kind = Kind::Xbox360, std::string_view serves = {},
                        bool motion = false);
    /// opensu-pads' service pad of kind `kind` at `node`, open at `lent` (its uinput descriptor, or
    /// its uhid one for a kind made through uhid), and an Xbox pad's motion node at `lentMotion`
    /// (-1 for none), which it now owns; never destroyed here.
    VirtualPad(Kind kind, int lent, std::filesystem::path node, int lentMotion = -1);
    VirtualPad(const VirtualPad&) = delete;
    VirtualPad& operator=(const VirtualPad&) = delete;
    ~VirtualPad();

    [[nodiscard]] Kind kind() const noexcept {
        return kind_;
    }

    /// Writes the events as the pad's input.
    void write(const std::vector<PadEvent>& events);
    /// Gives the pad's motion now; an Xbox pad without a motion node has none.
    void move(const Motion& motion);
    /// Holds the motion still where it last was: no turn, the same gravity. For a pad put at rest,
    /// whose last turn would otherwise go on.
    void still();
    /// Whether it carries the pad's motion.
    [[nodiscard]] bool hasMotion() const noexcept {
        return uhid_ != nullptr || motionFd_ >= 0;
    }

    /// Readable when the game has asked something of the motors; then `takeRumble`.
    [[nodiscard]] int rumbleFd() const noexcept;
    /// Answers what the game asked of the motors since the last call; the motors' newest state when
    /// it changed. The thread that polls `rumbleFd` only.
    [[nodiscard]] std::optional<Rumble> takeRumble();
    /// The strength a program last set with `FF_GAIN`, in percent: a service Xbox pad's, which
    /// the service plays at; 100 for any other.
    [[nodiscard]] int strength() const noexcept {
        return strength_;
    }

    /// A duplicate of its descriptor, for the shell to drive it with; until `reclaim` the shell
    /// answers its motors and this must not.
    [[nodiscard]] int lend();
    /// A duplicate of an Xbox pad's motion node's descriptor, lent with `lend`; -1 for none.
    [[nodiscard]] int lendMotion() const;
    /// Answers its motors again.
    void reclaim();

    /// Its evdev node, `/dev/input/event21`; empty when uinput did not say.
    [[nodiscard]] const std::filesystem::path& node() const noexcept {
        return node_;
    }

  private:
    /// Finds the new node and waits for udev to grant access to it; a game that enumerates
    /// before then cannot open it.
    void awaitAccess();
    void makeXbox(bool motion);
    /// The Xbox pad's motion node, with `uniq` as the pad has and its name followed by
    /// `motionSuffix`.
    void makeMotion(const std::string& identity, const std::string& uniq, std::string_view shown);
    void makeDualShock4();
    /// The Bluetooth Xbox pad and its motion node, each a uhid device.
    void makeWirelessXbox();
    /// Waits for the node the driver makes for the uhid pad with `uniq`, open to this user.
    void awaitDriver(const std::string& uniq);
    /// Its phys: a service pad's names the physical node it stands for.
    [[nodiscard]] std::string identity() const;

    /// Takes the pad's driver's output report, on uhid's thread.
    void reported(std::span<const std::uint8_t> output);

    Kind kind_;
    /// The physical node a service pad stands for; empty for the shell's own.
    std::string serves_;
    int fd_{-1};
    /// An Xbox pad's motion node; -1 for none.
    int motionFd_{-1};
    /// The motion last given, for `still`.
    Motion moved_{};
    RumbleEffects effects_;
    int strength_{100};
    /// A uhid pad's motors as its driver last set them, and what wakes `rumbleFd`.
    std::mutex reportedMutex_;
    std::optional<Rumble> reported_;
    int reportedWake_{-1};
    /// Ended first: its thread calls `reported`.
    std::unique_ptr<UhidDevice> uhid_;
    /// A wireless Xbox pad's motion node.
    std::unique_ptr<UhidDevice> uhidMotion_;
    DualShock4Report report_;
    XboxReport xboxReport_;
    std::filesystem::path node_;
    /// Another process made it (`lent`): never destroyed here.
    bool borrowed_{false};
};

} // namespace opensu::gamepad
