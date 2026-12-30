// pad_source — every controller openSU reads, whatever reads them, and who else sees them.
// One backend per OS, opened by `openPadSource` (picked in CMakeLists.txt): evdev on Linux
// (`EvdevPads`), which can grab the pads and give a game virtual pads of them; SDL's gamepads
// elsewhere (`SdlPads`), which only reads them, so its claims never take a pad from anyone. A
// game that plays real Wii Remotes itself (Dolphin on a Wii game) is held with them let go.
#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "chord_gate.hpp"
#include "device/battery.hpp"
#include "device/wii_remotes.hpp"
#include "event.hpp"
#include "forward_map.hpp"
#include "kept_pad_folder.hpp"
#include "motion.hpp"
#include "motion_turn.hpp"
#include "pad_order.hpp"
#include "pad_translator.hpp"
#include "wii_pointer_range.hpp"

#include "rumble.hpp"
#include "trigger_pulls.hpp"

namespace opensu::gamepad {

/// Whether a pad is a Joy-Con half on its own, two joined into one pad, or neither.
enum class JoyCons : std::uint8_t { None, Half, Joined };

/// A connected controller.
struct PadInfo {
    /// Which pad it is, as `Event::source` names it: the evdev node ("/dev/input/event12"), or
    /// SDL's joystick id ("sdl:3").
    std::string id;
    /// As the player knows it: a handheld's own controls by the handheld's name.
    std::string name;
    /// The device's unique id (a Bluetooth pad's address), or empty.
    std::string uniq;
    /// Its saved calibration's key (`calibrationKey`), from the device's own name.
    std::string calibration;
    JoyCons joyCons{JoyCons::None};
    /// A handheld's own controls.
    bool ownControls{false};

    bool operator==(const PadInfo&) const = default;
};

/// How strongly each pad rumbles, in percent, by `calibrationKey`.
using PadStrengths = std::map<std::string, int>;

/// Who else sees the pads.
enum class Claim : std::uint8_t {
    /// Everyone reads them.
    Free,
    /// Grabbed for openSU's own screens.
    Shell,
    /// Grabbed, with a virtual pad each for the game.
    Game,
    /// A game runs under another window: everyone reads them, the virtual pads rest.
    Away,
};

/// Whether a reader takes openSU's own virtual pads: the shell skips them, a game process
/// reads them.
enum class OwnVirtualPads : std::uint8_t {
    Skip,
    Read,
};

/// What a game's hold does with the real Wii Remotes read as pads.
enum class WiiRemoteHold : std::uint8_t {
    /// They are pads like any other.
    AsPads,
    /// The game plays them itself: they are closed, so nothing of openSU's reaches them or
    /// their
    /// driver, and opened again when the hold ends.
    ToGame,
};

/// Whether a held game reads the pads kept for Isolated Steam's sandbox (`keepVirtualPads`).
enum class KeptPads : std::uint8_t {
    /// It never sees them: each controller plays a virtual pad of its own.
    Unseen,
    /// A launch through the Steam client: the controllers play the kept pads, which are all the
    /// sandbox's Steam reads.
    Read,
};

/// Which pad a game is shown for every controller.
enum class PadShown : std::uint8_t {
    /// An Xbox pad, which carries the motion of a controller that has it.
    Xbox,
    /// The Xbox pad an emulator's own bindings name by GUID and button number
    /// (`HeldPads::padGuid`);
    /// it carries motion only where that very pad can.
    BoundXbox,
    /// A DualShock 4, for a game that reads that pad's motion itself; its buttons are
    /// PlayStation's.
    PlayStation,
};

class VirtualPad;

/// What a game that holds the pads is given.
struct HeldPads {
    /// "NAME=value" pairs it reads only the virtual pads with; empty when it reads the pads
    /// themselves.
    std::vector<std::string> environment;
    /// The SDL GUID of the pads made as `PadShown::BoundXbox` (`sdlGuid`); empty when the game
    /// reads the pads themselves.
    std::string padGuid;
    /// Whether the first of them has motion sensors under that GUID.
    bool motion{false};
};

class PadSource {
  public:
    PadSource() = default;
    PadSource(const PadSource&) = delete;
    PadSource& operator=(const PadSource&) = delete;
    PadSource(PadSource&&) = delete;
    PadSource& operator=(PadSource&&) = delete;
    virtual ~PadSource() = default;

    /// Whether the claims Shell and Game take the pads from other programs and give a game
    /// virtual pads; without it they read as Free and Away.
    [[nodiscard]] virtual bool grabs() const noexcept = 0;

    /// Control presses and releases, and pads connecting and leaving, since the last call.
    [[nodiscard]] virtual std::vector<Event> takeEvents() = 0;
    /// The pads connected now, player 1 first (`setOrder`). Any thread.
    [[nodiscard]] virtual std::vector<PadInfo> connected() const = 0;
    /// Where each connected pad's sticks and triggers stand now, by `PadInfo::id`. Any thread.
    [[nodiscard]] virtual std::map<std::string, PadAxes> axes() const = 0;
    /// The motion each connected pad with motion sensors last reported, by `PadInfo::id`; empty
    /// where pads' motion is not read. Any thread.
    [[nodiscard]] virtual std::map<std::string, Motion> motions() const {
        return {};
    }
    /// How far each pad with motion sensors turned since the last call, by `PadInfo::id`, its
    /// gyro taken report by report (`TurnTally`); empty where pads' motion is not read.
    [[nodiscard]] virtual std::map<std::string, Turn> takeTurns() {
        return {};
    }
    /// How far each connected pad's triggers were pulled since the last call, by `PadInfo::id`;
    /// empty where pads are not calibrated.
    [[nodiscard]] virtual std::map<std::string, TriggerPulls> takePulls() {
        return {};
    }
    /// The battery of the connected pad `pad`, or nothing for a wired pad, one that does not say,
    /// or one that left. Any thread.
    [[nodiscard]] virtual std::optional<device::BatteryStatus>
    battery(const PadInfo& pad) const = 0;

    /// Claims every pad for a game (Game), its virtual pads sending what `map` says, the real Wii
    /// Remotes as `remotes` says, the kept pads as `kept` says, each pad made as `shown` says.
    /// Returns what the game needs to read only the virtual pads and to know them.
    virtual HeldPads hold(ForwardMap map, WiiRemoteHold remotes, KeptPads kept, PadShown shown) = 0;
    /// The environment `hold` would give a game with the pads connected now, the kept pads Unseen,
    /// for what starts before the game does; empty where a game reads the pads themselves. Any
    /// thread.
    [[nodiscard]] virtual std::vector<std::string> gameEnvironment() const {
        return {};
    }
    /// The game is over: the map is dropped and `after` (Free or Shell) applies.
    virtual void release(Claim after) = 0;
    /// While held, the virtual pads send what `map` says from now on, the same pads kept and
    /// nothing else changed. Returns once applied.
    virtual void setForwardMap(ForwardMap map) = 0;
    /// Moves between claims of the same game state: Game and Away while a game runs, Shell and
    /// Free otherwise. Returns once applied.
    virtual void claim(Claim claim) = 0;
    /// Rests the virtual pads while blocked; on unblocking they take up the pads' axes again.
    virtual void setBlocked(bool blocked) = 0;
    /// The chords whose buttons never reach the game (`ChordGate`); returns once applied.
    virtual void setChords(ChordTriggers chords) = 0;
    /// Presses and lets go of Guide on the virtual pad of `source` (`PadInfo::id`), or of the first
    /// pad when empty; nothing while it rests, or where there is none.
    virtual void tapGuide(const std::string& /*source*/) {
    }
    /// Each pad's measured axes, found by its `calibrationKey`, for every pad now and to come.
    /// Returns once applied.
    virtual void setCalibrations(PadCalibrations calibrations) = 0;
    /// Where the screen is in the Wii Remotes' camera views (`WiiPointer::setRange`), for every
    /// remote now and to come. Any thread.
    virtual void setWiiPointerRange(const WiiPointerRange& range) = 0;
    /// How strongly every pad rumbles, in percent of its full strength, now and as each connects;
    /// until told, each keeps the strength it has.
    /// Any thread.
    virtual void setRumbleStrength(int percent) = 0;
    /// Each pad's own strength, in percent of what `setRumbleStrength` gives it, by
    /// `calibrationKey`; a pad without one plays all of it. Nothing where openSU does not carry the
    /// rumble (`grabs`). Any thread.
    virtual void setPadStrengths(const PadStrengths& /*strengths*/) {
    }
    /// The pad `id` starts a game: it is player 1 until the game is over or the player sets an
    /// order.
    virtual void setLead(const std::string& /*id*/) {
    }
    /// Puts the pads in the player's `order` (`standing`), now and as each connects, in the game
    /// running as well.
    virtual void setOrder(const PadOrder& /*order*/) {
    }
    /// Joins the Joy-Con half `id` with a lone other half, or splits the pair `id`; nothing for a
    /// pad that is neither, or when no other half is there.
    virtual void joinJoyCons(const std::string& /*id*/, bool /*joined*/) {
    }
    /// Plays `rumble` on the pad `source` (`PadInfo::id`), or on every one when empty, at the
    /// strength set. Main loop only.
    virtual void rumble(const std::string& source, const Rumble& rumble) = 0;
    /// Takes the first pad's virtual pad from it, for a player on another openSU to play the
    /// seat: it rests for the pad until `returnPad`. Null when no virtual pad serves a game.
    /// Returns once applied.
    virtual std::shared_ptr<VirtualPad> lendPad() = 0;
    /// The pad plays its virtual pad again. Returns once applied.
    virtual void returnPad() = 0;
    /// The first kept virtual pad no controller drives, for a player with no pad here, while the
    /// game held reads the kept pads (`KeptPads::Read`); games that started with the kept pads see
    /// no other. Null when none is free or the game held does not read them. It is free again once
    /// let go.
    virtual std::shared_ptr<VirtualPad> seatPad() = 0;
    /// A pad of its own that carries motion, for a player with no pad here whose pad has sensors
    /// and a game shown `shown`, of an id no pad here carries, at rest; the caller answers its
    /// rumble. Null, and the log says why, where none can be made.
    virtual std::shared_ptr<VirtualPad> motionPad(PadShown /*shown*/) {
        return nullptr;
    }
    /// The first pad plays `seat`, a guest's seat, in place of its own virtual pad until the game
    /// is released, so the player here takes that player's port. False where no pad can.
    /// Returns once applied.
    virtual bool takeSeat(std::shared_ptr<VirtualPad> seat) = 0;
    /// Keeps `count` virtual pads, making or ending them, and returns their nodes once applied;
    /// fewer when they cannot be made. 0 lets every kept pad go. The folder of `places` shows the
    /// first, and each other from when a controller or a guest plays it until the next game is
    /// held. Any thread.
    virtual std::vector<std::filesystem::path> keepVirtualPads(std::size_t count,
                                                               const KeptPadPlaces& places) = 0;
};

struct PadSourceOptions {
    /// A hidden run reads only pads linked into this directory (evdev, which creates it), or none
    /// (SDL); nothing for the system's pads.
    std::optional<std::filesystem::path> hiddenInputs{};
    /// Where the DolphinBars whose slots are read as Wii Remotes are found (evdev); nothing reads
    /// none, as a process that is not the shell, which reads them for every other.
    std::optional<device::HidPlaces> barSlots{};
    OwnVirtualPads own{OwnVirtualPads::Skip};
    /// opensu-pads' directory, the shell's alone: while its lock (`PadServiceLock`) is held, the
    /// pads it serves are borrowed from it (evdev). Empty for every other reader, which reads the
    /// service's pads as pads.
    std::filesystem::path padServiceDir{};
    /// A television's screen whatever SDL calls it, so its remote is keys (SDL).
    bool television{false};
};

/// This OS's pads. Throws std::system_error when they cannot be watched.
[[nodiscard]] std::unique_ptr<PadSource> openPadSource(const PadSourceOptions& options);

} // namespace opensu::gamepad
