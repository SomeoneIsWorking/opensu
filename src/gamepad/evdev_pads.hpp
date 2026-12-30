// evdev_pads — every controller, read from evdev for as long as opensu runs; Linux's
// `PadSource`. A pad connected later is picked up when its node appears, and takes the claim in
// force. The claim says who else sees the pads: Free leaves them to everyone; Shell grabs them so
// nothing else (Steam above all, which opens Big Picture on Guide) sees them; Game grabs them and
// gives the game one virtual Xbox pad per pad, Guide reaching opensu alone; Away lets them
// go while a game runs and another window has the focus, its virtual pads resting. opensu
// reads every pad in every claim. The buttons of a bound chord never reach the game (`ChordGate`,
// through each pad's `PadTranslator`), and the game's mapping (`ForwardMap`) applies to its virtual
// pads only. While blocked, the virtual pads rest, so the Guide menu's input never reaches the
// game. Only gamepad nodes and a Wii Remote's parts are opened: a pad's separate motion sensor node
// and its hidraw node are never read or grabbed. Virtual pads can be kept: they exist, at rest,
// until let go, and under Game the pads drive them in connection order before any other is made, so
// a program given only their nodes up front (Isolated Steam's sandbox) still gets the game's input.
// A Bluetooth Wii Remote is one pad (`WiiRemoteLayout`): its Nunchuk or Classic Controller and its
// IR camera, devices of their own sharing the remote's parent device, are read as part of it, each
// held until its remote is there; where the camera says the remote points comes as Pointer events,
// read in the range set (`setWiiPointerRange`). The shell also reads each slot of a DolphinBar in
// Wii Remote mode (`WiiSlot`) as a pad while a remote answers there, asking every second, and finds
// the bars again as hidraw nodes come and go. A hold for a game that plays the real remotes itself
// (`WiiRemoteHold::ToGame`) closes every remote's devices and the bars' slots, and opens none
// until the hold ends; a remote's part is told from sysfs, never by opening it. A game's rumble on
// a virtual pad plays on the pad that drives it, scaled to the strength here (`setRumbleStrength`),
// which every pad driving none takes as its gain; one driving a virtual pad keeps full gain, so the
// strength applies once, and on pads that ignore the gain (InputPlumber's) too.
//
// opensu-pads reads the pads as the service (`PadReader::Service`): every servable pad is held for
// every program with a service pad of its own (Guide and the back buttons forwarded, no stand-in).
// A pad the kernel presents whole with its motion (`EvdevDevice::wholeHandheld`, the ROG Ally's)
// is served like any other, its service pad an Xbox pad with a motion node of its own that SDL
// pairs with it (`VirtualPad`'s motion), so games read its motion through openSU's pad too and the
// menus and calibration apply to it. A pad another reader holds is tried again
// every second. A service pad's rumble plays at the gain a program
// set on it (FF_GAIN), which the service sets to its own strength. The seat's openSU borrows the
// controllers through a session (`PadLender`): the service lends each controller's grabbed
// devices, its motors and its service pad, then neither reads nor plays them until the session
// ends, when it takes them up again with their grabs held. The shell reads a borrowed controller
// as its own and drives its service pad in every claim: the game's pad under Game, the controller
// whole under Free and Away, at rest under Shell; it makes no pad of its own for it.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include <poll.h>
#include <sys/types.h>

#include "evdev_device.hpp"
#include "event.hpp"
#include "forward_map.hpp"
#include "pad_handover.hpp"
#include "pad_rumble.hpp"
#include "pad_source.hpp"
#include "pad_translator.hpp"
#include "virtual_keyboard.hpp"
#include "virtual_pad.hpp"
#include "wii_slot.hpp"

namespace opensu::gamepad {

/// Whom an `EvdevPads` reads the pads for.
enum class PadReader : std::uint8_t {
    /// openSU's shell.
    Shell,
    /// opensu-pads, which serves every program.
    Service,
};

class EvdevPads final : public PadSource {
  public:
    /// Reads every pad node in `inputDir`, and the slots of the DolphinBars `barSlots` shows, now
    /// and as they appear, unclaimed (Free), for `reader`. `serviceDir` is opensu-pads' directory:
    /// the shell leaves the pads it serves to it while its lock is held there and reads their axes
    /// from it; the service publishes them there (none: never). `foreign`, for a hidden run, holds
    /// the ids of the system's own pads: no game is shown one. Throws std::system_error when the
    /// directory cannot be watched.
    EvdevPads(std::filesystem::path inputDir, std::optional<device::HidPlaces> barSlots,
              OwnVirtualPads own, PadReader reader = PadReader::Shell,
              std::filesystem::path serviceDir = {},
              std::optional<std::vector<VirtualPad::UsbId>> foreign = {});
    EvdevPads(const EvdevPads&) = delete;
    EvdevPads& operator=(const EvdevPads&) = delete;
    EvdevPads(EvdevPads&&) = delete;
    EvdevPads& operator=(EvdevPads&&) = delete;
    ~EvdevPads() override;

    [[nodiscard]] bool grabs() const noexcept override {
        return true;
    }

    /// Control presses and releases, and pads connecting and leaving, since the last call.
    [[nodiscard]] std::vector<Event> takeEvents() override;

    /// The pads connected now, player 1 first. Any thread.
    [[nodiscard]] std::vector<PadInfo> connected() const override;

    /// Where each connected pad's sticks stand now, by `PadInfo::id`. Any thread.
    [[nodiscard]] std::map<std::string, PadAxes> axes() const override;
    [[nodiscard]] std::map<std::string, Motion> motions() const override;
    [[nodiscard]] std::map<std::string, Turn> takeTurns() override;
    [[nodiscard]] std::map<std::string, TriggerPulls> takePulls() override;

    /// The kernel's power supply named after the pad's unique id (its Bluetooth address).
    [[nodiscard]] std::optional<device::BatteryStatus> battery(const PadInfo& pad) const override;

    /// Claims every pad for a game (Game), its virtual pads sending what `map` says. Returns what
    /// the game needs in its environment to read only the virtual pads: SDL hides every other
    /// controller, the grabbed ones included. Empty when a pad could not be grabbed, since hiding
    /// it would leave the game without it; a pad another reader holds alone reaches no game
    /// anyway, so it is left to that reader and gets no virtual pad.
    HeldPads hold(ForwardMap map, WiiRemoteHold remotes, KeptPads kept, PadShown shown) override;
    [[nodiscard]] std::vector<std::string> gameEnvironment() const override;
    /// The game is over: the map is dropped and `after` (Free or Shell) applies; the virtual pads
    /// are gone on return.
    void release(Claim after) override;
    /// Moves between claims of the same game state: Game and Away while a game runs, Shell and
    /// Free otherwise. Returns once applied.
    void claim(Claim claim) override;

    /// Rests the virtual pads while blocked; on unblocking they take up the pads' axes again.
    void setBlocked(bool blocked) override;

    /// The chords whose buttons never reach the game (`ChordGate`); returns once applied.
    void setForwardMap(ForwardMap map) override;
    void setChords(ChordTriggers chords) override;
    void tapGuide(const std::string& source) override;
    void setWiiPointerRange(const WiiPointerRange& range) override;

    /// Keeps `count` virtual pads, making or ending them, and returns their nodes once applied;
    /// fewer when uinput refuses one. 0 lets every kept pad go. Any thread.
    std::shared_ptr<VirtualPad> lendPad() override;
    void returnPad() override;
    std::shared_ptr<VirtualPad> seatPad() override;
    std::shared_ptr<VirtualPad> motionPad(PadShown shown) override;
    bool takeSeat(std::shared_ptr<VirtualPad> seat) override;
    void setCalibrations(PadCalibrations calibrations) override;
    void setRumbleStrength(int percent) override;
    void setPadStrengths(const PadStrengths& strengths) override;
    /// Under the service: only `user`, the seat's, may borrow the controllers. Any thread.
    void setSessionUser(uid_t user) noexcept;
    void rumble(const std::string& source, const Rumble& rumble) override;
    void setLead(const std::string& id) override;
    void setOrder(const PadOrder& order) override;
    void joinJoyCons(const std::string& id, bool joined) override;
    std::vector<std::filesystem::path> keepVirtualPads(std::size_t count,
                                                       const KeptPadPlaces& places) override;

  private:
    struct Pad {
        /// An evdev pad, or a Bluetooth Wii Remote's buttons, its virtual pad read by `forwarding`.
        Pad(EvdevDevice opened, Forwarding forwarding);
        /// The remote in a DolphinBar's slot.
        explicit Pad(WiiSlot& slot);

        /// The pad's id (`PadInfo::id`): its node.
        [[nodiscard]] std::string id() const;
        [[nodiscard]] const std::string& name() const;
        /// The layout for what the remote has plugged in now; nothing for another pad.
        [[nodiscard]] std::optional<WiiRemoteLayout> layoutNow() const;
        /// The translator started again from the devices' present state, as `layout` reads them.
        void restart(const ChordTriggers& chords, const ForwardMap& map,
                     const PadCalibrations& calibrations);
        /// Its measured axes among `calibrations`, or none.
        [[nodiscard]] PadCalibration calibrationIn(const PadCalibrations& calibrations) const;
        /// Reads its axes and its gyroscope by its calibration among `calibrations` from now on.
        void calibrate(const PadCalibrations& calibrations);
        /// The events `read` from `part` as the translator reads them.
        [[nodiscard]] std::vector<PadEvent> translatable(const std::vector<PadEvent>& read,
                                                         WiiRemotePart part) const;
        [[nodiscard]] std::vector<PadEvent>
        translatable(const std::vector<WiiPartEvent>& read) const;
        [[nodiscard]] PadCapabilities capabilities() const;
        /// The events `read` from Joy-Con half `half` as the translator reads them.
        [[nodiscard]] std::vector<PadEvent> fromJoyCon(const std::vector<PadEvent>& read,
                                                       JoyConSide half) const;

        /// The bar's slot, owned by `slots_`; null for an evdev pad.
        WiiSlot* slot{nullptr};
        /// The game's view of this pad, under Game and Away: a kept pad, or `made`.
        VirtualPad* output{nullptr};
        /// The virtual pad made for this pad when no kept one was free.
        std::shared_ptr<VirtualPad> made;
        /// A borrowed pad's virtual pad for a game shown another kind than `made`.
        std::shared_ptr<VirtualPad> own;
        /// The virtual pad a borrowed pad plays: its own or another's, so that the pads stand in a
        /// game's list in player order (`seatPlayers`).
        std::shared_ptr<VirtualPad> seat;
        Motion moved;
        /// What its gyroscope reads at rest.
        GyroRest gyroRest{};
        /// Its motors, opened when a game first rumbles its virtual pad; closed with the virtual
        /// pad, which ends what they play.
        std::optional<PadMotors> motors;
        /// The evdev device, or nothing for a bar's slot.
        std::optional<EvdevDevice> device;
        /// How a Wii Remote's devices read as a pad; nothing for another pad.
        std::optional<WiiRemoteLayout> layout;
        /// A Wii Remote's Nunchuk or Classic Controller, read as part of this pad.
        std::optional<EvdevDevice> extension;
        /// A Wii Remote's IR camera, and where it says the remote points.
        std::optional<EvdevDevice> camera;
        /// Its motion sensors, read but never grabbed, and their last sample.
        std::optional<EvdevDevice> motion;
        /// A Joy-Con half: which one, and how it reads, alone or joined with `partner`.
        struct JoyCon {
            JoyConSide side;
            JoyConLayout layout;
            /// What is held on this half and on the partner.
            JoyConHold held{};
            JoyConHold partnerHeld{};
        };
        /// Nothing for another pad.
        std::optional<JoyCon> joycon;
        /// The other Joy-Con half, joined to this one.
        std::optional<EvdevDevice> partner;
        PadTranslator translator;
        /// A borrowed pad's motors, opened for the shell by the service.
        OwnedFd motorsFd;
        /// A borrowed controller's service pad's motion node, lent before the pad itself.
        OwnedFd madeMotionFd;
        WiiPointer pointer;
        /// Who reads its virtual pad.
        Forwarding forwarding{Forwarding::Game};
        /// Under the service, lent to the shell, which reads and drives it; in the shell, borrowed
        /// from the service, its virtual pad the service's pad (`made`).
        bool lent{false};
        /// Whether the report being read carried its sensors' timestamp.
        bool stamped{false};
        bool grabbed{false};
        /// Another reader holds it alone: no virtual pad, and a hold does not miss it.
        bool elsewhere{false};
        /// The virtual pad follows the pad, rather than resting.
        bool live{false};
        /// Its motors refused a rumble, said once.
        bool motorsRefused{false};
    };

    /// A rumble for the pad `source`, or for every one when empty.
    struct AskedRumble {
        std::string source;
        Rumble rumble;
    };

    /// What `rumble` was asked, oldest first, for the reading thread to play; under `mutex_`.
    std::vector<AskedRumble> askedRumble_;

    /// The pads whose Guide the game is to get a tap of, for the reading thread; under `mutex_`.
    std::vector<std::string> guideTaps_;

    /// Pairs to split and halves to join, by pad id, for the reading thread; under `mutex_`.
    struct JoyConAsk {
        std::string id;
        bool joined;
    };
    std::vector<JoyConAsk> joyConAsks_;

    /// What the main thread asked for; applied by the reading thread.
    struct Wanted {
        Claim claim{Claim::Free};
        bool blocked{false};
        ChordTriggers chords;
        ForwardMap map;
        PadCalibrations calibrations;
        PadOrder order;
        /// The pad that started the game.
        std::optional<PadPlace> lead;
        WiiRemoteHold remotes{WiiRemoteHold::AsPads};
        WiiPointerRange pointer;
        /// The kind of the virtual Xbox pads made for the game held.
        VirtualPad::Kind xbox{VirtualPad::Kind::Xbox360};
        /// Which pad the game held is shown.
        PadShown shown{PadShown::Xbox};
        /// Whether the game held reads the kept pads, which the controllers then play.
        KeptPads kept{KeptPads::Unseen};
        /// How strongly the pads rumble, in percent, once told.
        std::optional<int> rumble;
        /// Each pad's own share of it.
        PadStrengths strengths;
        /// How many virtual pads are kept.
        std::size_t keep{0};
        /// The first pad's virtual pad is lent to a remote player.
        bool lent{false};
        /// The guest's seat the first pad plays in place of its own virtual pad.
        std::shared_ptr<VirtualPad> seat;
        /// Bumped per request, so a caller can wait for its own to be applied.
        std::uint64_t serial{0};
    };

    void run(const std::stop_token& stop);
    void wake() const;
    /// Wakes the worker and waits until it has applied `serial`.
    void awaitApplied(std::unique_lock<std::mutex>& lock, std::uint64_t serial);
    /// Sets the claim and waits until it applies.
    void request(std::unique_lock<std::mutex>& lock, Claim claim);
    void scan();
    void add(const std::filesystem::path& node, bool joins = true);
    /// Puts the pads, and the list of them, in player order; whether any moved.
    bool arrange();
    /// Brings every pad to `wanted`.
    void applyAll(const Wanted& wanted);
    /// In the shell: shares the virtual pads out so that the first a game lists is player 1's, the
    /// next player 2's and so on. A game that takes the pads as listed then has them in the
    /// player's order, a running one as well.
    void seatPlayers(const Wanted& wanted);
    /// Rests what `pad` drives and takes it away.
    void unseat(Pad& pad);
    /// Splits the pairs and joins the halves asked for, by the buttons held on them or from openSU.
    void changeJoyCons(std::vector<Event>& events);
    void splitJoyCons(Pad& pad);
    void joinJoyCons(Pad& half, std::vector<Event>& events);
    /// Makes `pad` a pad: claimed as the others are, listed and announced.
    void connect(std::unique_ptr<Pad> pad);
    /// Reads `part` (an extension or a camera) as part of the Wii Remote pad that shares its
    /// parent, or holds it until that remote is there.
    void addPart(EvdevDevice part);
    /// Gives `pad` the part when it is its remote's and that place is free; false otherwise.
    bool attach(Pad& pad, EvdevDevice& part);
    /// Sets `pad`'s gain: `percent`, or full while it drives a virtual pad; a service pad's gain
    /// is always `percent`, which the service applies. Under the service, the gain of the pad's
    /// service pad.
    void setRumble(const Pad& pad, int percent) const;
    /// `percent` as `pad` plays it, by its own strength in `strengths`.
    [[nodiscard]] static int strengthOf(const Pad& pad, int percent, const PadStrengths& strengths);
    void playAsked(const AskedRumble& asked);
    /// Answers what the game asked of `output`'s motors and plays it on the pad that drives it.
    void forwardRumble(VirtualPad& output);
    /// Where `pad`'s sticks and triggers stand.
    [[nodiscard]] static PadAxes axesOf(Pad& pad);
    /// Whether opensu-pads serves the controllers, so the shell borrows them rather than opening
    /// them.
    [[nodiscard]] bool served() const;
    /// Opens `pad`'s motors: the borrowed descriptor, or its node.
    static PadMotors& openMotors(Pad& pad);
    /// Starts a session the shell asked for, ends one the other side closed, and in the shell
    /// takes what the service lent or asks again for a session.
    void handOver(const pollfd& lender, const pollfd& session, std::vector<Event>& events);
    /// Under the service: lends every pad to the session.
    void lendAll();
    /// Under the service: lends `pad` to the session, if one is open.
    void lend(Pad& pad);
    /// Under the service: the session ended; every lent pad is read and played here again.
    void reclaimAll();
    /// In the shell: takes the devices the service lent, connecting each pad once its service pad
    /// came; drops every borrowed pad when the session ends.
    void takeLent(std::vector<Event>& events);
    /// Brings a borrowed pad to `wanted`.
    bool applyLent(Pad& pad, const Wanted& wanted);
    /// Gives `pad` the motion sensors beside it in the input directory, if it has any.
    void findMotion(Pad& pad) const;
    /// Takes a motion sample's events into `pad`, its virtual pad moved at each report.
    void readMotion(Pad& pad, const std::vector<PadEvent>& read);
    /// Makes `pad`'s virtual pad as `shown` says, with its motion when it has sensors; an Xbox pad
    /// of kind `xbox` when that one cannot be made. Throws std::system_error when neither can.
    [[nodiscard]] std::shared_ptr<VirtualPad> makeVirtualPad(const Pad& pad, VirtualPad::Kind xbox,
                                                             PadShown shown) const;
    /// A pad that carries motion for a game shown `shown`, standing for `serves`; null, and the
    /// log says why, when none can be made.
    [[nodiscard]] std::shared_ptr<VirtualPad> makeMotionPad(VirtualPad::Kind xbox, PadShown shown,
                                                            const std::string& serves) const;
    /// A DualShock 4 standing for `serves`; null, and the log says why, when none can be made.
    [[nodiscard]] std::shared_ptr<VirtualPad> makeDualShock4(const std::string& serves) const;
    /// Whether a game shown `shown` can play a pad of kind `kind`.
    [[nodiscard]] static bool suits(VirtualPad::Kind kind, PadShown shown);
    /// The virtual pad a borrowed pad plays: the service's, or under a game shown another kind one
    /// of the shell's own.
    std::shared_ptr<VirtualPad> standInFor(Pad& pad, const Wanted& wanted, bool game) const;
    /// The file name of the physical node a pad's virtual pad stands for, under the service;
    /// empty for the shell's.
    [[nodiscard]] std::string servesOf(const Pad& pad) const;
    /// The ids of the pads connected; the mutex held.
    [[nodiscard]] std::vector<VirtualPad::UsbId>
    connectedUsbIds(const std::unique_lock<std::mutex>& held) const;
    /// The Xbox kind no connected pad, service pad or kept pad shares an id with; the mutex held.
    [[nodiscard]] VirtualPad::Kind xboxKind(const std::unique_lock<std::mutex>& held) const;
    /// The kept pads' Xbox kind (`VirtualPad::keptBeside`), apart from every other pad's; the
    /// mutex held.
    [[nodiscard]] VirtualPad::Kind keptXboxKind(const std::unique_lock<std::mutex>& held) const;
    /// Whether `output` is one of the kept pads.
    [[nodiscard]] bool isKept(const VirtualPad* output) const;
    /// The DualShock 4 kind no connected pad shares an id with; the mutex held.
    [[nodiscard]] std::optional<VirtualPad::Kind>
    dualShock4Kind(const std::unique_lock<std::mutex>& held) const;
    /// What keeps a game shown `shown` to the virtual pads, its Xbox one an `xbox`; the mutex held.
    [[nodiscard]] std::vector<std::string>
    environmentWith(VirtualPad::Kind xbox, PadShown shown,
                    const std::unique_lock<std::mutex>& held) const;
    /// Gives `pad` its extension, or takes it away when `extension` is nothing.
    void setExtension(Pad& pad, std::optional<EvdevDevice> extension);
    /// Reads `pad` with the layout for what its remote has plugged in now.
    void relayout(Pad& pad);
    /// Joins Joy-Con `pad` with its other half `partner`, or holds it sideways when nothing.
    void setPartner(Pad& pad, std::optional<EvdevDevice> partner);
    /// Opens the slots of the bars there are now that are not open yet, unless the remotes are
    /// the game's.
    void openSlots();
    /// Asks every slot whether a remote is there; a pad whose remote left is dropped.
    void askSlots(std::vector<Event>& events);
    /// The pad of `slot`'s remote, or null.
    [[nodiscard]] Pad* padOf(const WiiSlot& slot) const;
    /// Removes pad `index`, its virtual pad rested, reporting it gone.
    void drop(std::size_t index, std::vector<Event>& events);
    /// Closes every Wii Remote's devices and the bars' slots for a game that plays them itself.
    void letGoOfWiiRemotes();
    /// Brings a pad to `wanted`; false when it could not be grabbed.
    bool apply(Pad& pad, const Wanted& wanted);
    /// Makes or ends kept virtual pads until `count` are kept; a pad whose kept one ends is left
    /// without one, for `apply` to give it another.
    void keep(std::size_t count);
    /// A kept virtual pad no pad drives, or null.
    [[nodiscard]] VirtualPad* freeKept() const;
    /// The nodes of the first kept pad and of those with a player; with the mutex.
    [[nodiscard]] std::vector<std::filesystem::path> playedKept() const;
    /// A controller drives `output` from now on; with the mutex.
    void drive(const VirtualPad* output);
    /// `output` is no longer driven by a controller (`driven_`).
    void undrive(const VirtualPad* output);
    /// Writes a pad's translated events: its keyboard keys to the virtual keyboard, the rest to
    /// its virtual pad.
    void write(Pad& pad, const std::vector<PadEvent>& events);
    void publish(std::vector<Event>& events);
    /// The service tries again for the pads another reader held, once `regrabAt_` is due.
    void regrab();

    std::filesystem::path inputDir_;
    std::optional<device::HidPlaces> barSlots_;
    OwnVirtualPads own_;
    PadReader reader_;
    std::filesystem::path serviceDir_;
    /// Under the service, the seat's user, the only one who may hold a session.
    std::atomic<uid_t> sessionUser_{static_cast<uid_t>(-1)};
    std::unique_ptr<PadLender> lender_;
    std::optional<PadHandoverSession> session_;
    /// In the shell, the session the controllers are borrowed through, and when to ask again.
    std::optional<PadHandoverSession> borrowed_;
    std::chrono::steady_clock::time_point borrowAt_{};
    /// Borrowed pads waiting for their service pad, by physical node name.
    std::map<std::string, std::unique_ptr<Pad>> arriving_;
    int wake_{-1};
    int watch_{-1};
    /// The watch of `inputDir_`, and of the bars' hidraw nodes (-1 when there is none).
    int inputWatch_{-1};
    int hidWatch_{-1};

    // Reading thread only.
    std::vector<std::unique_ptr<Pad>> pads_;
    /// Pads came, left or moved since `seatPlayers`.
    bool reseat_{false};
    /// Extensions and cameras whose remote is not here yet.
    std::vector<EvdevDevice> loose_;
    /// When the service next tries again for the pads another reader holds.
    std::chrono::steady_clock::time_point regrabAt_{};
    /// The bars' slots open, with a remote or not.
    std::vector<std::unique_ptr<WiiSlot>> slots_;
    /// Slots that could not be opened, said once each.
    std::set<std::filesystem::path> refusedSlots_;
    std::chrono::steady_clock::time_point asked_{};
    std::vector<std::shared_ptr<VirtualPad>> kept_;
    /// Made once a game's mapping presses keyboard keys.
    std::unique_ptr<VirtualKeyboard> keyboard_;
    /// `kept_` for `seatPad`, under the mutex.
    std::vector<std::shared_ptr<VirtualPad>> seats_;
    /// The kept pads a controller drives, under the mutex.
    std::vector<const VirtualPad*> driven_;
    /// The ids each connected pad shows a game by its id, a service pad's physical pad's too,
    /// under the mutex.
    std::map<std::string, std::vector<VirtualPad::UsbId>> connectedIds_;
    /// The ids no game is shown, in a hidden run.
    const std::optional<std::vector<VirtualPad::UsbId>> foreign_;
    /// The kinds of the service pads the shell drives, which a game is kept to.
    std::vector<VirtualPad::Kind> lentKinds_;
    Wanted applied_;
    bool missed_{false};

    device::ControllerBatteries batteries_;
    mutable std::mutex mutex_;
    /// The virtual pad lent, as the reading thread last left it.
    std::shared_ptr<VirtualPad> lentPad_;
    std::condition_variable appliedChanged_;
    Wanted wanted_;
    std::uint64_t appliedSerial_{0};
    /// Whether the first pad's virtual pad is an Xbox one with motion.
    bool appliedMotion_{false};
    bool appliedMissed_{false};
    std::vector<Event> events_;
    std::vector<PadInfo> connected_;
    std::map<std::string, PadAxes> axes_;
    /// Each pad's motion at its sensors' last report.
    std::map<std::string, Motion> motions_;
    /// Each pad's turn since `takeTurns` last took it.
    std::map<std::string, TurnTally> turns_;
    /// Each pad's trigger pulls since `takePulls` last took them.
    std::map<std::string, PullTally> pulls_;
    std::vector<std::filesystem::path> keptNodes_;
    /// What a sandbox sees of the kept pads, while any are kept.
    std::optional<KeptPadFolder> keptFolder_;
    /// The kind of the kept virtual pads, while any are kept.
    std::optional<VirtualPad::Kind> keptKind_;

    std::jthread thread_;
};

} // namespace opensu::gamepad
