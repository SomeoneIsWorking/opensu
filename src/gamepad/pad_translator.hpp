// pad_translator — turns one physical pad's evdev events into an Xbox 360-layout virtual pad's
// events and into openSU's controls.
//
// Codes follow the kernel's gamepad API (BTN_SOUTH, ABS_X, ABS_HAT0X, ...), which xpad,
// hid-playstation and hid-nintendo share; only ranges and d-pad style differ, so a pad's axes are
// rescaled to the virtual pad's and a d-pad reported as buttons becomes the hat. Analogue triggers
// are also L2 and R2 controls, with hysteresis. Start and Select held together stand in for Guide
// in openSU's controls (`GuideStandIn`), in every claim. For a game openSU holds
// (`Forwarding::Game`) Guide is never forwarded: it belongs to opensu. A handheld's Guide long
// press (`KEY_PROG2`, the ROG Ally's, which reports no release) is the one event `GuideHold`; its
// quick settings button (`KEY_PROG1`) is the `QuickMenu` control. For every program
// (`Forwarding::Everything`, opensu-pads) Guide and the back buttons are forwarded as pressed and
// nothing stands in. What the virtual pad gets passes a `ChordGate`, so a bound chord's buttons
// stay with opensu, while the controls carry every edge. The game's mapping (`ForwardMap`) applies
// to the virtual pad only: a button presses its mapped buttons, a tap of a modifier presses them
// for as long as the modifier was held (`tapEnds`, `endTap`, which lets go in a report of its
// own, so a game that reads the pad's state sees it), and a game chord holds its buttons while its
// partner is down. A mapped keyboard key goes to `forward` as its evdev key (below BTN_MISC), for
// the reader to send on a virtual keyboard. Pure state, so it is tested without devices.
#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <vector>

#include "chord_gate.hpp"
#include "event.hpp"
#include "forward_map.hpp"
#include "guide_stand_in.hpp"
#include "hall_correction.hpp"
#include "pad_calibration.hpp"

namespace opensu::gamepad {

/// The kernel's grip buttons (BTN_GRIPL to BTN_GRIPR2), which Ubuntu 24.04's headers do not name.
inline constexpr std::uint16_t gripLeft = 0x224;
inline constexpr std::uint16_t gripRight = 0x225;
inline constexpr std::uint16_t gripLeft2 = 0x226;
inline constexpr std::uint16_t gripRight2 = 0x227;

/// One evdev event, without its timestamp.
struct PadEvent {
    std::uint16_t type{};
    std::uint16_t code{};
    std::int32_t value{};

    friend bool operator==(const PadEvent&, const PadEvent&) = default;
};

/// What a physical pad reports: its keys and its absolute axes with their ranges.
struct PadCapabilities {
    std::set<std::uint16_t> keys;
    std::map<std::uint16_t, AxisRange> axes;
    /// Its west face button is BTN_WEST and its north BTN_NORTH, as Sony's drivers report them;
    /// otherwise they are BTN_X and BTN_Y the other way round, as xpad reports them.
    bool positionalFaces{false};

    /// A device is a gamepad when it has the south face button and a left stick.
    [[nodiscard]] bool isGamepad() const;
};

/// The virtual pad's ranges (xpad's): sticks signed 16-bit, triggers 8-bit.
inline constexpr AxisRange virtualStick{-32768, 32767};

/// Who reads the virtual pad: a game openSU holds, or every program.
enum class Forwarding : std::uint8_t { Game, Everything };

/// Where a pad's two sticks stand, on `virtualStick`'s scale; y grows downwards.
struct Sticks {
    std::int32_t leftX{};
    std::int32_t leftY{};
    std::int32_t rightX{};
    std::int32_t rightY{};

    friend bool operator==(const Sticks&, const Sticks&) = default;
};
inline constexpr AxisRange virtualTrigger{0, 255};

/// Where a pad's sticks and analogue triggers stand, on the virtual pad's scales.
struct PadAxes {
    Sticks sticks;
    std::int32_t leftTrigger{};
    std::int32_t rightTrigger{};
    /// The sticks and triggers as the pad read them, before its calibration.
    RawAxes raw;

    friend bool operator==(const PadAxes&, const PadAxes&) = default;
};
/// How far an analogue trigger travels before it is L2 or R2, and how far back before it is
/// released; the gap keeps a trigger resting near one point from chattering.
inline constexpr float triggerPressAt = 0.5f;
inline constexpr float triggerReleaseAt = 0.3f;
/// How far the left stick must move from centre, as a fraction of its travel, before it is a
/// direction.
inline constexpr float stickDirectionAt = 0.5f;

/// The virtual pad's event for its control `out`, with `level` saying how each control stands (0
/// or 1, or a trigger's travel): a key, a trigger's axis, or the hat axis `out` shares with its
/// opposite. Nothing for a control the virtual pad lacks.
[[nodiscard]] std::optional<PadEvent>
virtualPadEvent(Button out, const std::function<std::int32_t(Button)>& level);

/// The key a pad reports a button the virtual pad's games do not get with: Guide, a handheld's
/// quick settings button or a back button. Nothing for any other.
[[nodiscard]] std::optional<std::uint16_t> ownKey(Button button);

class PadTranslator {
  public:
    explicit PadTranslator(PadCapabilities physical, Forwarding forwarding = Forwarding::Game);

    /// The chords whose buttons are kept from the virtual pad.
    void setChords(ChordTriggers chords);
    /// Who reads the virtual pad from now on; the caller rests or resumes it around the change.
    void setForwarding(Forwarding forwarding) noexcept {
        forwarding_ = forwarding;
    }
    [[nodiscard]] Forwarding forwarding() const noexcept {
        return forwarding_;
    }
    /// What the virtual pad sends for each button and game chord from now on. The game chords are
    /// kept from the virtual pad as `setChords`'s are. Returns what a virtual pad in use gets at
    /// once: the buttons let go and the axes moved; a button the map adds waits for its next press.
    std::vector<PadEvent> setForwardMap(ForwardMap map);

    /// The pad's measured axes, applied before everything else, and the trigger's pull, which
    /// turns on the hall-effect correction (`HallTerms`); empty reads them as reported.
    void setCalibration(PadCalibration calibration);

    /// Translates one physical event read at `at`: what the virtual pad should receive goes to
    /// `forward`, control presses and releases for opensu to `controls`.
    void translate(const PadEvent& in, std::vector<PadEvent>& forward, std::vector<Event>& controls,
                   ChordGate::Clock::time_point at);

    /// When the tap pressed last lets go, while one is held.
    [[nodiscard]] std::optional<ChordGate::Clock::time_point> tapEnds() const noexcept {
        return tapEnds_;
    }
    /// Lets go of the tap held, as its time comes or another tap starts.
    void endTap(std::vector<PadEvent>& forward);
    /// Presses Guide on the virtual pad at `at`, until `tapEnds`.
    void tapGuide(ChordGate::Clock::time_point at, std::vector<PadEvent>& forward);

    /// Events that bring the virtual pad to rest: every held key released, every axis centred.
    [[nodiscard]] std::vector<PadEvent> rest() const;
    /// Events that take the virtual pad from rest to the physical pad's axes. Held keys stay up
    /// until pressed again, so the press that closed the menu does not reach the game.
    [[nodiscard]] std::vector<PadEvent> resume() const;

    /// The physical pad's sticks and triggers as last translated.
    [[nodiscard]] PadAxes axes() const;

  private:
    void forwardKey(std::uint16_t code, std::int32_t value, std::vector<PadEvent>& forward);
    void forwardAxis(std::uint16_t code, std::int32_t value, std::vector<PadEvent>& forward);
    /// Gives the virtual pad stick axis `code`, centred when the map stills its stick.
    void forwardStick(std::uint16_t code, std::int32_t value, std::vector<PadEvent>& forward);
    /// Gives the virtual pad the sticks as `correctedSticks` reads them.
    void forwardSticks(std::vector<PadEvent>& forward);
    /// The sticks as the virtual pad and a remote host get them: through the hall correction in
    /// force, if any.
    [[nodiscard]] Sticks correctedSticks() const;
    /// The correction the sticks get once the calibration measured the trigger's pull: the
    /// defaults, with what the calibration measured in their place.
    [[nodiscard]] std::optional<HallTerms> hallInForce() const;
    /// Hears `edges` through the chord gate, for a game openSU holds: each goes to `controls`, and
    /// the virtual pad follows what the gate lets pass.
    void gate(const std::vector<Event>& edges, std::vector<PadEvent>& forward,
              std::vector<Event>& controls, ChordGate::Clock::time_point at);
    /// The gate's chords: `setChords`'s and the forward map's.
    void applyTriggers();
    /// Gives the virtual pad what physical `button` presses, as the pad holds it, or at rest where
    /// the gate keeps it back.
    void sync(Button button, std::vector<PadEvent>& forward);
    /// Gives the virtual pad each of `outputs` as every source of it stands now.
    void syncOutputs(const std::set<Button>& outputs, std::vector<PadEvent>& forward);
    /// Gives the virtual keyboard each of `codes` as every source of it stands now.
    void syncKeys(const std::vector<std::uint16_t>& codes, std::vector<PadEvent>& forward);
    /// Presses what `button` presses, for a modifier let out as a tap at `at`, until `tapEnds`.
    void tap(Button button, ChordGate::Clock::time_point at, std::vector<PadEvent>& forward);
    /// Holds the buttons of game chord `chord` until its partner is released.
    void holdChord(const Chord& chord, std::vector<PadEvent>& forward);
    /// The buttons a mapping takes from: the virtual pad's and the back buttons, and Guide for
    /// every program.
    [[nodiscard]] std::span<const Button> sources() const noexcept;
    /// Whether the physical pad holds `button`; an analogue trigger past its press point.
    [[nodiscard]] bool held(Button button) const;
    /// Virtual button `out`'s value from every source of it: 0 or 1, or a trigger's travel.
    [[nodiscard]] std::int32_t level(Button out) const;
    /// Whether any source of keyboard key `code` holds it.
    [[nodiscard]] bool keyDown(std::uint16_t code) const;
    void control(Button button, bool pressed, std::vector<Event>& controls);
    void hatControls(const PadEvent& axis, std::vector<Event>& controls);
    void stickControls(const PadEvent& axis, std::vector<Event>& controls);

    PadCapabilities physical_;
    Forwarding forwarding_;
    GuideStandIn standIn_;
    ChordGate gate_;
    ChordTriggers chords_;
    ForwardMap map_;
    /// The buttons of each game chord played, by its partner, until the partner is released.
    std::map<Button, std::set<Button>> chordHeld_;
    /// The buttons a tap presses until `tapEnds_`.
    std::set<Button> tapping_;
    std::optional<ChordGate::Clock::time_point> tapEnds_;
    /// When each button last went down, for how long its tap lasts.
    std::map<Button, ChordGate::Clock::time_point> pressedAt_;
    /// The keyboard keys of each game chord played, by its partner, and those a tap presses.
    std::map<Button, std::vector<std::uint16_t>> chordKeysHeld_;
    std::vector<std::uint16_t> tappingKeys_;
    /// The virtual pad's state as last forwarded, by (type, code).
    std::map<std::pair<std::uint16_t, std::uint16_t>, std::int32_t> state_;
    /// The physical pad's keys held, by code.
    std::map<Button, bool> keys_;
    /// The physical triggers on the virtual pad's scale, and whether each is L2 or R2 held.
    std::map<Button, std::int32_t> triggers_;
    std::map<Button, bool> triggerHeld_;
    /// D-pad buttons held, for pads that report the d-pad as buttons.
    std::map<std::uint16_t, bool> dpad_;
    /// Directions held from the hat and from the left stick, so each reports once.
    std::map<Button, bool> hatHeld_;
    std::map<Button, bool> stickHeld_;
    Sticks sticks_;
    PadCalibration calibration_;
    std::optional<HallTerms> sticksTerms_;
    /// Whether a stick's two axes are forwarded together: a gate or the hall terms join them.
    bool sticksJoined_{false};
    RawAxes raw_;
};

} // namespace opensu::gamepad
