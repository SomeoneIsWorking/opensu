#include "pad_translator.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <tuple>
#include <utility>

#include <linux/input-event-codes.h>

namespace opensu::gamepad {
namespace {

/// Face, shoulder, menu and stick buttons the virtual pad carries, with openSU's name for
/// each. BTN_NORTH and BTN_WEST are BTN_X and BTN_Y, as xpad reports the Xbox X and Y. Guide
/// reaches the game only as a chord's output: the physical Guide is read before this table.
using KeyButton = std::pair<std::uint16_t, Button>;
constexpr KeyButton forwardedKeys[] = {
    {BTN_SOUTH, Button::A},       {BTN_EAST, Button::B},      {BTN_NORTH, Button::X},
    {BTN_WEST, Button::Y},        {BTN_TL, Button::L1},       {BTN_TR, Button::R1},
    {BTN_SELECT, Button::Select}, {BTN_START, Button::Start}, {BTN_THUMBL, Button::L3},
    {BTN_THUMBR, Button::R3},     {BTN_MODE, Button::Guide},
};

/// The kernel's grip buttons (BTN_GRIPL to BTN_GRIPR2), which Ubuntu 24.04's headers do not name.
constexpr std::uint16_t gripLeft = 0x224;
constexpr std::uint16_t gripRight = 0x225;
constexpr std::uint16_t gripLeft2 = 0x226;
constexpr std::uint16_t gripRight2 = 0x227;

/// The back buttons as an Xbox Elite pad's paddles, xpad's and InputPlumber's: P1 to P4 are
/// R4, R5, L4 and L5; and as the kernel's grip buttons (the ROG Ally's M1 and M2, upper right
/// and left). They reach the game only as what a mapping sends for them.
constexpr KeyButton backKeys[] = {
    {BTN_TRIGGER_HAPPY5, Button::R4}, {BTN_TRIGGER_HAPPY6, Button::R5},
    {BTN_TRIGGER_HAPPY7, Button::L4}, {BTN_TRIGGER_HAPPY8, Button::L5},
    {gripRight, Button::R4},          {gripLeft, Button::L4},
    {gripRight2, Button::R5},         {gripLeft2, Button::L5},
};

/// Every button a mapping can take for a game: the virtual pad's and the back buttons.
constexpr std::array<Button, padButtons.size() + backButtons.size()> gameSources = [] {
    std::array<Button, padButtons.size() + backButtons.size()> all{};
    std::ranges::copy(backButtons, std::ranges::copy(padButtons, all.begin()).out);
    return all;
}();

/// Every button every program gets: the game's and Guide.
constexpr std::array<Button, gameSources.size() + 1> everythingSources = [] {
    std::array<Button, gameSources.size() + 1> all{};
    *std::ranges::copy(gameSources, all.begin()).out = Button::Guide;
    return all;
}();

/// The button `code` is, among the pad keys and the back buttons; `None` for another code.
Button keyButton(std::uint16_t code, bool positionalFaces) {
    if (positionalFaces && (code == BTN_NORTH || code == BTN_WEST)) {
        return code == BTN_WEST ? Button::X : Button::Y;
    }
    for (const auto& table :
         {std::span<const KeyButton>{forwardedKeys}, std::span<const KeyButton>{backKeys}}) {
        if (const auto key = std::ranges::find(table, code, &KeyButton::first);
            key != table.end()) {
            return key->second;
        }
    }
    return Button::None;
}

bool isStick(std::uint16_t code) {
    return code == ABS_X || code == ABS_Y || code == ABS_RX || code == ABS_RY;
}

/// The member of `sticks` that stick axis `code` sets.
std::int32_t& stickAxis(Sticks& sticks, std::uint16_t code) {
    switch (code) {
    case ABS_X:
        return sticks.leftX;
    case ABS_Y:
        return sticks.leftY;
    case ABS_RX:
        return sticks.rightX;
    default:
        return sticks.rightY;
    }
}

/// The virtual trigger axis a physical trigger axis drives; older Xbox One firmware reports
/// triggers as brake and gas.
std::uint16_t triggerAxis(std::uint16_t code) {
    return code == ABS_BRAKE ? ABS_Z : code == ABS_GAS ? ABS_RZ : code;
}

std::int32_t rescale(std::int32_t value, AxisRange from, AxisRange to) {
    if (from.max <= from.min) {
        return to.min;
    }
    const double t = static_cast<double>(std::clamp(value, from.min, from.max) - from.min) /
                     (from.max - from.min);
    return static_cast<std::int32_t>(std::lround(to.min + t * (to.max - to.min)));
}

/// How long `tapGuide` holds Guide: several frames of a game that reads the pad's state.
constexpr std::chrono::milliseconds guideTapLasts{100};

} // namespace

bool PadCapabilities::isGamepad() const {
    return keys.contains(BTN_SOUTH) && axes.contains(ABS_X) && axes.contains(ABS_Y);
}

PadTranslator::PadTranslator(PadCapabilities physical, Forwarding forwarding)
    : physical_{std::move(physical)}, forwarding_{forwarding} {
    for (const auto& [code, range] : physical_.axes) {
        const std::uint16_t measured = triggerAxis(code);
        if (measured < raw_.range.size()) {
            raw_.range.at(measured) = range;
        }
    }
}

PadAxes PadTranslator::axes() const {
    const auto travel = [this](Button trigger) {
        const auto found = triggers_.find(trigger);
        return found != triggers_.end() ? found->second : 0;
    };
    return PadAxes{.sticks = correctedSticks(),
                   .leftTrigger = travel(Button::L2),
                   .rightTrigger = travel(Button::R2),
                   .raw = raw_};
}

void PadTranslator::setChords(ChordTriggers chords) {
    chords_ = std::move(chords);
    applyTriggers();
}

std::vector<PadEvent> PadTranslator::setForwardMap(ForwardMap map) {
    map_ = std::move(map);
    chordHeld_.clear();
    chordKeysHeld_.clear();
    applyTriggers();
    std::vector<PadEvent> changes;
    syncOutputs({padButtons.begin(), padButtons.end()}, changes);
    forwardSticks(changes);
    std::erase_if(changes, [](const PadEvent& change) {
        return change.type == EV_KEY && change.value != 0;
    });
    if (!changes.empty()) {
        changes.push_back(PadEvent{EV_SYN, SYN_REPORT, 0});
    }
    return changes;
}

void PadTranslator::applyTriggers() {
    ChordTriggers triggers = chords_;
    for (const auto& [chord, buttons] : map_.chords) {
        triggers.chords.insert(chord);
    }
    for (const auto& [chord, codes] : map_.chordKeys) {
        triggers.chords.insert(chord);
    }
    gate_.setTriggers(std::move(triggers));
}

void PadTranslator::translate(const PadEvent& in, std::vector<PadEvent>& forward,
                              std::vector<Event>& controls, ChordGate::Clock::time_point at) {
    if (in.type == EV_SYN && in.code == SYN_REPORT) {
        forward.push_back(in);
        return;
    }
    std::vector<Event> edges;
    if (in.type == EV_KEY) {
        // 2 is autorepeat, which a pad never needs forwarded or reported.
        if (in.value == 2) {
            return;
        }
        const bool pressed = in.value != 0;
        if (in.code == BTN_MODE) {
            keys_[Button::Guide] = pressed;
            control(Button::Guide, pressed, edges);
        } else if (in.code == KEY_PROG1) {
            keys_[Button::QuickMenu] = pressed;
            control(Button::QuickMenu, pressed, edges);
        } else if (in.code == KEY_PROG2) {
            // Down and up at once: a signal, no button to hold or to keep from the game.
            if (pressed) {
                controls.push_back(Event{.kind = Event::Kind::GuideHold, .pressed = true});
            }
        } else if (in.code >= BTN_DPAD_UP && in.code <= BTN_DPAD_RIGHT) {
            // A d-pad reported as buttons becomes the hat the virtual pad has.
            dpad_[in.code] = pressed;
            const auto held = [this](std::uint16_t code) {
                const auto found = dpad_.find(code);
                return found != dpad_.end() && found->second;
            };
            const bool vertical = in.code == BTN_DPAD_UP || in.code == BTN_DPAD_DOWN;
            const std::int32_t value =
                vertical ? (held(BTN_DPAD_DOWN) ? 1 : 0) - (held(BTN_DPAD_UP) ? 1 : 0)
                         : (held(BTN_DPAD_RIGHT) ? 1 : 0) - (held(BTN_DPAD_LEFT) ? 1 : 0);
            const std::uint16_t hat = vertical ? ABS_HAT0Y : ABS_HAT0X;
            hatControls({EV_ABS, hat, value}, edges);
        } else if ((in.code == BTN_TL2 && !physical_.axes.contains(ABS_Z) &&
                    !physical_.axes.contains(ABS_BRAKE)) ||
                   (in.code == BTN_TR2 && !physical_.axes.contains(ABS_RZ) &&
                    !physical_.axes.contains(ABS_GAS))) {
            // A digital trigger drives the analogue one fully.
            const Button button = in.code == BTN_TL2 ? Button::L2 : Button::R2;
            triggers_[button] = pressed ? virtualTrigger.max : 0;
            triggerHeld_[button] = pressed;
            control(button, pressed, edges);
        } else if (const Button button = keyButton(in.code, physical_.positionalFaces);
                   button != Button::None) {
            keys_[button] = pressed;
            control(button, pressed, edges);
        }
    } else if (in.type == EV_ABS) {
        const auto range = physical_.axes.find(in.code);
        if (range == physical_.axes.end()) {
            return;
        }
        const std::uint16_t measured = triggerAxis(in.code);
        const auto calibrated = calibration_.axes.find(measured);
        if (measured < raw_.value.size()) {
            raw_.value.at(measured) = in.value;
        }
        if (isStick(in.code)) {
            const std::int32_t value = calibrated != calibration_.axes.end()
                                           ? stickValue(in.value, calibrated->second, virtualStick)
                                           : rescale(in.value, range->second, virtualStick);
            stickAxis(sticks_, in.code) = value;
            if (sticksJoined_) {
                forwardSticks(forward);
            } else {
                forwardStick(in.code, value, forward);
            }
            stickControls(in, edges);
        } else if (in.code == ABS_Z || in.code == ABS_RZ || in.code == ABS_BRAKE ||
                   in.code == ABS_GAS) {
            const Button button = triggerAxis(in.code) == ABS_Z ? Button::L2 : Button::R2;
            const std::int32_t value =
                calibrated != calibration_.axes.end()
                    ? triggerValue(in.value, calibrated->second, virtualTrigger)
                    : rescale(in.value, range->second, virtualTrigger);
            triggers_[button] = value;
            if (sticksTerms_ && button == Button::L2) {
                forwardSticks(forward);
            }
            const float travel = static_cast<float>(value) / virtualTrigger.max;
            bool& held = triggerHeld_[button];
            if (held ? travel <= triggerReleaseAt : travel >= triggerPressAt) {
                held = !held;
                control(button, held, edges);
            } else {
                sync(button, forward);
            }
        } else if (in.code == ABS_HAT0X || in.code == ABS_HAT0Y) {
            hatControls({EV_ABS, in.code, std::clamp(in.value, -1, 1)}, edges);
        }
    }
    const std::vector<Event> heard = standIn_.feed(edges, at);
    if (forwarding_ == Forwarding::Everything) {
        // Every program reads the pad whole, with no chord kept from it; Select and Start held
        // still stand in for Guide in openSU's controls.
        controls.insert(controls.end(), heard.begin(), heard.end());
        for (const Event& edge : edges) {
            sync(edge.button, forward);
        }
        return;
    }
    gate(heard, forward, controls, at);
}

void PadTranslator::gate(const std::vector<Event>& edges, std::vector<PadEvent>& forward,
                         std::vector<Event>& controls, ChordGate::Clock::time_point at) {
    for (const Event& edge : edges) {
        // opensu hears every edge; it plays the chords from them with its own gate.
        controls.push_back(edge);
        // The stick goes to the game as it moves; its directions are no chord's d-pad.
        if (edge.stick) {
            continue;
        }
        if (edge.pressed) {
            pressedAt_[edge.button] = at;
        }
        for (const ChordGate::Step& step : gate_.feed(edge.button, edge.pressed, at)) {
            if (step.kind == ChordGate::Step::Kind::Chord) {
                holdChord(step.chord, forward);
            } else if (step.kind != ChordGate::Step::Kind::Edge) {
                continue;
            } else if (step.button == edge.button && step.pressed && !edge.pressed) {
                tap(step.button, at, forward);
            } else {
                sync(step.button, forward);
            }
        }
        if (const auto chord = chordHeld_.find(edge.button);
            !edge.pressed && chord != chordHeld_.end()) {
            const std::set<Button> outputs = std::move(chord->second);
            chordHeld_.erase(chord);
            syncOutputs(outputs, forward);
        }
        if (const auto chord = chordKeysHeld_.find(edge.button);
            !edge.pressed && chord != chordKeysHeld_.end()) {
            const std::vector<std::uint16_t> codes = std::move(chord->second);
            chordKeysHeld_.erase(chord);
            syncKeys(codes, forward);
        }
        sync(edge.button, forward);
    }
}

void PadTranslator::sync(Button button, std::vector<PadEvent>& forward) {
    syncOutputs(map_.outputOf(button), forward);
    syncKeys(map_.keysOf(button), forward);
}

void PadTranslator::syncKeys(const std::vector<std::uint16_t>& codes,
                             std::vector<PadEvent>& forward) {
    for (const std::uint16_t code : codes) {
        forwardKey(code, keyDown(code) ? 1 : 0, forward);
    }
}

bool PadTranslator::keyDown(std::uint16_t code) const {
    const auto has = [code](const std::vector<std::uint16_t>& codes) {
        return std::ranges::find(codes, code) != codes.end();
    };
    if (has(tappingKeys_) || std::ranges::any_of(chordKeysHeld_, [&has](const auto& chord) {
            return has(chord.second);
        })) {
        return true;
    }
    return std::ranges::any_of(sources(), [this, &has](Button source) {
        return gate_.passes(source) && held(source) && has(map_.keysOf(source));
    });
}

std::optional<PadEvent> virtualPadEvent(Button out,
                                        const std::function<std::int32_t(Button)>& level) {
    const auto on = [&level](Button button) {
        return level(button) > 0 ? 1 : 0;
    };
    if (out == Button::L2 || out == Button::R2) {
        return PadEvent{EV_ABS, static_cast<std::uint16_t>(out == Button::L2 ? ABS_Z : ABS_RZ),
                        level(out)};
    }
    if (out == Button::Up || out == Button::Down) {
        return PadEvent{EV_ABS, ABS_HAT0Y, on(Button::Down) - on(Button::Up)};
    }
    if (out == Button::Left || out == Button::Right) {
        return PadEvent{EV_ABS, ABS_HAT0X, on(Button::Right) - on(Button::Left)};
    }
    if (const auto key = std::ranges::find(forwardedKeys, out, &KeyButton::second);
        key != std::end(forwardedKeys)) {
        return PadEvent{EV_KEY, key->first, on(out)};
    }
    return std::nullopt;
}

std::optional<std::uint16_t> ownKey(Button button) {
    if (button == Button::Guide) {
        return BTN_MODE;
    }
    if (button == Button::QuickMenu) {
        return KEY_PROG1;
    }
    const auto* const back = std::ranges::find(backKeys, button, &KeyButton::second);
    return back == std::end(backKeys) ? std::nullopt : std::optional{back->first};
}

void PadTranslator::syncOutputs(const std::set<Button>& outputs, std::vector<PadEvent>& forward) {
    const std::function<std::int32_t(Button)> levels = [this](Button button) {
        return level(button);
    };
    for (const Button out : outputs) {
        if (const std::optional<PadEvent> event = virtualPadEvent(out, levels)) {
            if (event->type == EV_KEY) {
                forwardKey(event->code, event->value, forward);
            } else {
                forwardAxis(event->code, event->value, forward);
            }
        } else if (const auto back = std::ranges::find(backKeys, out, &KeyButton::second);
                   forwarding_ == Forwarding::Everything && back != std::end(backKeys)) {
            forwardKey(back->first, level(out) > 0 ? 1 : 0, forward);
        }
    }
}

std::span<const Button> PadTranslator::sources() const noexcept {
    if (forwarding_ == Forwarding::Everything) {
        return everythingSources;
    }
    return gameSources;
}

void PadTranslator::tap(Button button, ChordGate::Clock::time_point at,
                        std::vector<PadEvent>& forward) {
    endTap(forward);
    tapping_ = map_.outputOf(button);
    tapping_.erase(Button::Guide);
    tappingKeys_ = map_.keysOf(button);
    if (tapping_.empty() && tappingKeys_.empty()) {
        return;
    }
    syncOutputs(tapping_, forward);
    syncKeys(tappingKeys_, forward);
    const auto pressed = pressedAt_.find(button);
    tapEnds_ = pressed != pressedAt_.end() ? at + (at - pressed->second) : at;
}

void PadTranslator::endTap(std::vector<PadEvent>& forward) {
    if (!tapEnds_) {
        return;
    }
    tapEnds_.reset();
    const std::set<Button> outputs = std::move(tapping_);
    const std::vector<std::uint16_t> keys = std::move(tappingKeys_);
    tapping_.clear();
    tappingKeys_.clear();
    const std::size_t before = forward.size();
    syncOutputs(outputs, forward);
    syncKeys(keys, forward);
    if (forward.size() != before) {
        // A report of its own: no pad report closes it.
        forward.push_back(PadEvent{EV_SYN, SYN_REPORT, 0});
    }
}

void PadTranslator::tapGuide(ChordGate::Clock::time_point at, std::vector<PadEvent>& forward) {
    endTap(forward);
    tapping_ = {Button::Guide};
    syncOutputs(tapping_, forward);
    forward.push_back(PadEvent{EV_SYN, SYN_REPORT, 0});
    tapEnds_ = at + guideTapLasts;
}

void PadTranslator::holdChord(const Chord& chord, std::vector<PadEvent>& forward) {
    if (const auto found = map_.chords.find(chord); found != map_.chords.end()) {
        chordHeld_[chord.trigger] = found->second;
        syncOutputs(found->second, forward);
    }
    if (const auto found = map_.chordKeys.find(chord); found != map_.chordKeys.end()) {
        chordKeysHeld_[chord.trigger] = found->second;
        syncKeys(found->second, forward);
    }
}

bool PadTranslator::held(Button button) const {
    const auto in = [button](const std::map<Button, bool>& states) {
        const auto found = states.find(button);
        return found != states.end() && found->second;
    };
    if (button == Button::L2 || button == Button::R2) {
        return in(triggerHeld_);
    }
    if (button == Button::Up || button == Button::Down || button == Button::Left ||
        button == Button::Right) {
        return in(hatHeld_);
    }
    const auto found = keys_.find(button);
    return found != keys_.end() && found->second;
}

std::int32_t PadTranslator::level(Button out) const {
    const bool trigger = out == Button::L2 || out == Button::R2;
    const std::int32_t full = trigger ? virtualTrigger.max : 1;
    const bool chorded = std::ranges::any_of(chordHeld_, [out](const auto& chord) {
        return chord.second.contains(out);
    });
    if (tapping_.contains(out) || chorded) {
        return full;
    }
    std::int32_t value = 0;
    for (const Button source : sources()) {
        if (!map_.sends(source, out) || !gate_.passes(source)) {
            continue;
        }
        if (trigger && (source == Button::L2 || source == Button::R2)) {
            // A trigger sent to a trigger keeps its travel.
            const auto travel = triggers_.find(source);
            value = std::max(value, travel != triggers_.end() ? travel->second : 0);
        } else if (held(source)) {
            value = full;
        }
    }
    return value;
}

std::vector<PadEvent> PadTranslator::rest() const {
    std::vector<PadEvent> out;
    for (const auto& [key, value] : state_) {
        if (value != 0) {
            out.push_back(PadEvent{key.first, key.second, 0});
        }
    }
    out.push_back(PadEvent{EV_SYN, SYN_REPORT, 0});
    return out;
}

std::vector<PadEvent> PadTranslator::resume() const {
    std::vector<PadEvent> out;
    for (const auto& [key, value] : state_) {
        if (key.first == EV_ABS && value != 0) {
            out.push_back(PadEvent{key.first, key.second, value});
        }
    }
    out.push_back(PadEvent{EV_SYN, SYN_REPORT, 0});
    return out;
}

void PadTranslator::forwardKey(std::uint16_t code, std::int32_t value,
                               std::vector<PadEvent>& forward) {
    auto& slot = state_[{EV_KEY, code}];
    if (slot == value) {
        return;
    }
    slot = value;
    forward.push_back(PadEvent{EV_KEY, code, value});
}

void PadTranslator::forwardAxis(std::uint16_t code, std::int32_t value,
                                std::vector<PadEvent>& forward) {
    auto& slot = state_[{EV_ABS, code}];
    if (slot == value) {
        return;
    }
    slot = value;
    forward.push_back(PadEvent{EV_ABS, code, value});
}

void PadTranslator::setCalibration(PadCalibration calibration) {
    calibration_ = std::move(calibration);
    sticksTerms_ = hallInForce();
    sticksJoined_ = sticksTerms_.has_value() ||
                    std::ranges::any_of(calibration_.gates, [](const StickGate& gate) {
                        return !gate.empty();
                    });
}

std::optional<HallTerms> PadTranslator::hallInForce() const {
    if (!calibration_.triggerPullX) {
        return std::nullopt;
    }
    HallTerms terms;
    // A calibrated stick already rests at centre.
    if (calibration_.axes.contains(ABS_X)) {
        terms.leftIdleX = 0.0f;
    }
    if (calibration_.axes.contains(ABS_RX)) {
        terms.rightIdleX = 0.0f;
    }
    terms.triggerPullX = *calibration_.triggerPullX;
    return terms;
}

Sticks PadTranslator::correctedSticks() const {
    if (!sticksJoined_) {
        return sticks_;
    }
    const auto unit = [](std::int32_t value) {
        return std::clamp(static_cast<float>(value) / static_cast<float>(virtualStick.max), -1.0f,
                          1.0f);
    };
    const auto stick = [](float value) {
        return static_cast<std::int32_t>(std::lround(value * static_cast<float>(virtualStick.max)));
    };
    const auto pulled = triggers_.find(Button::L2);
    const std::int32_t leftTrigger = pulled != triggers_.end() ? pulled->second : 0;
    StickPositions sticks{unit(sticks_.leftX), unit(sticks_.leftY), unit(sticks_.rightX),
                          unit(sticks_.rightY)};
    // The trigger's pull off, then the gate it was measured over, then the deadzone.
    if (sticksTerms_) {
        sticks = unpulled(sticks,
                          static_cast<float>(leftTrigger) / static_cast<float>(virtualTrigger.max),
                          *sticksTerms_);
    }
    std::tie(sticks.leftX, sticks.leftY) =
        ontoCircle(sticks.leftX, sticks.leftY, calibration_.gates[0]);
    std::tie(sticks.rightX, sticks.rightY) =
        ontoCircle(sticks.rightX, sticks.rightY, calibration_.gates[1]);
    if (sticksTerms_) {
        sticks = deadzoned(sticks, *sticksTerms_);
    }
    return Sticks{.leftX = stick(sticks.leftX),
                  .leftY = stick(sticks.leftY),
                  .rightX = stick(sticks.rightX),
                  .rightY = stick(sticks.rightY)};
}

void PadTranslator::forwardSticks(std::vector<PadEvent>& forward) {
    const Sticks sticks = correctedSticks();
    forwardStick(ABS_X, sticks.leftX, forward);
    forwardStick(ABS_Y, sticks.leftY, forward);
    forwardStick(ABS_RX, sticks.rightX, forward);
    forwardStick(ABS_RY, sticks.rightY, forward);
}

void PadTranslator::forwardStick(std::uint16_t code, std::int32_t value,
                                 std::vector<PadEvent>& forward) {
    const Stick stick = code == ABS_X || code == ABS_Y ? Stick::Left : Stick::Right;
    forwardAxis(code, map_.stilled.contains(stick) ? 0 : value, forward);
}

void PadTranslator::control(Button button, bool pressed, std::vector<Event>& controls) {
    Event event;
    event.kind = Event::Kind::Button;
    event.button = button;
    event.pressed = pressed;
    controls.push_back(event);
}

void PadTranslator::hatControls(const PadEvent& axis, std::vector<Event>& controls) {
    const std::int32_t value = axis.value;
    const bool vertical = axis.code == ABS_HAT0Y;
    const Button negative = vertical ? Button::Up : Button::Left;
    const Button positive = vertical ? Button::Down : Button::Right;
    for (const auto& [button, on] :
         {std::pair{negative, value < 0}, std::pair{positive, value > 0}}) {
        bool& held = hatHeld_[button];
        if (held != on) {
            held = on;
            control(button, on, controls);
        }
    }
}

void PadTranslator::stickControls(const PadEvent& axis, std::vector<Event>& controls) {
    const std::uint16_t code = axis.code;
    const std::int32_t value = axis.value;
    if (code != ABS_X && code != ABS_Y) {
        return;
    }
    const AxisRange range = physical_.axes.at(code);
    const float half = static_cast<float>(range.max - range.min) * 0.5f;
    const float centred =
        half > 0.0f ? (static_cast<float>(value - range.min) - half) / half : 0.0f;
    const bool vertical = code == ABS_Y;
    const Button negative = vertical ? Button::Up : Button::Left;
    const Button positive = vertical ? Button::Down : Button::Right;
    for (const auto& [button, on] : {std::pair{negative, centred < -stickDirectionAt},
                                     std::pair{positive, centred > stickDirectionAt}}) {
        bool& held = stickHeld_[button];
        if (held != on) {
            held = on;
            control(button, on, controls);
            controls.back().stick = true;
        }
    }
}

} // namespace opensu::gamepad
