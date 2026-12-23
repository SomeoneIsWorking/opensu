#include "button_map.hpp"

#include <algorithm>

namespace opensu::input {
namespace {

using gamepad::Button;

/// Why `combo` cannot be sent, or empty.
std::string refusal(const Combo& combo) {
    return keyName(combo.key) ? std::string{} : "that key cannot be sent";
}

/// The evdev codes `combo` presses, Ctrl, Shift and Alt first; none off Linux.
#if defined(__linux__)
std::vector<std::uint16_t> keyCodes(const Combo& combo) {
    std::vector<std::uint16_t> codes;
    if (combo.ctrl) {
        codes.push_back(evdevCode(keys::LeftControl));
    }
    if (combo.shift) {
        codes.push_back(evdevCode(keys::LeftShift));
    }
    if (combo.alt) {
        codes.push_back(evdevCode(keys::LeftAlt));
    }
    codes.push_back(evdevCode(combo.key));
    return codes;
}
#else
std::vector<std::uint16_t> keyCodes(const Combo& /*combo*/) {
    return {};
}
#endif

/// Why a mouse cannot move at `speed` percent, or empty.
std::string speedRefusal(int speed) {
    return speed >= slowestMouse && speed <= fastestMouse
               ? std::string{}
               : "the mouse's speed runs from " + std::to_string(slowestMouse) + "% to " +
                     std::to_string(fastestMouse) + "%";
}

/// Why `output` cannot be kept, or empty.
std::string refusal(const GyroMouse& output) {
    return speedRefusal(output.speed);
}

/// A mouse button is never refused.
std::string refusal(MouseButton /*button*/) {
    return {};
}

/// Why `action` cannot be on a button, or empty.
std::string refusal(Action action) {
    return takesPadChord(action) ? std::string{}
                                 : std::string{label(action)} + " cannot be on a button";
}

/// Why `output` cannot be sent, or empty.
std::string refusal(const PadOutput& output) {
    for (const Button button : output) {
        if (std::ranges::find(gamepad::padButtons, button) == gamepad::padButtons.end()) {
            return buttonLabel(button) + " cannot be sent to a game";
        }
    }
    return {};
}

} // namespace

bool mappable(Button button) noexcept {
    return std::ranges::find(gamepad::padButtons, button) != gamepad::padButtons.end() ||
           std::ranges::find(gamepad::backButtons, button) != gamepad::backButtons.end();
}

std::string describe(const PadOutput& output, BackNames back) {
    if (output.empty()) {
        return "Nothing";
    }
    std::string text;
    for (const Button button : output) {
        text += (text.empty() ? "" : " + ") + buttonLabel(button, back);
    }
    return text;
}

std::string describe(const GyroMouse& output) {
    return "Gyro mouse, " + std::to_string(output.speed) + "%";
}

std::string_view spelling(MouseButton button) noexcept {
    switch (button) {
    case MouseButton::Left:
        return "left";
    case MouseButton::Right:
        return "right";
    case MouseButton::Middle:
        return "middle";
    case MouseButton::WheelUp:
        return "wheelUp";
    case MouseButton::WheelDown:
        return "wheelDown";
    }
    return {};
}

std::optional<MouseButton> mouseButtonNamed(std::string_view text) noexcept {
    for (const MouseButton button : mouseButtons) {
        if (spelling(button) == text) {
            return button;
        }
    }
    return std::nullopt;
}

std::string describe(MouseButton button) {
    switch (button) {
    case MouseButton::Left:
        return "Left click";
    case MouseButton::Right:
        return "Right click";
    case MouseButton::Middle:
        return "Middle click";
    case MouseButton::WheelUp:
        return "Wheel up";
    case MouseButton::WheelDown:
        return "Wheel down";
    }
    return {};
}

std::string describe(const StickMouse& output) {
    return "Mouse, " + std::to_string(output.speed) + "%";
}

std::string stickLabel(gamepad::Stick stick) {
    return stick == gamepad::Stick::Left ? "Left stick" : "Right stick";
}

std::string describe(const ButtonOutput& output) {
    if (const auto* combo = std::get_if<Combo>(&output)) {
        return describe(*combo) + " key";
    }
    if (const auto* gyro = std::get_if<GyroMouse>(&output)) {
        return describe(*gyro);
    }
    if (const auto* click = std::get_if<MouseButton>(&output)) {
        return describe(*click);
    }
    if (const auto* action = std::get_if<Action>(&output)) {
        return std::string{label(*action)};
    }
    return describe(std::get<PadOutput>(output));
}

std::string describe(const ChordOutput& output) {
    if (const auto* action = std::get_if<Action>(&output)) {
        return std::string{label(*action)};
    }
    if (const auto* combo = std::get_if<Combo>(&output)) {
        return describe(*combo) + " key";
    }
    if (const auto* click = std::get_if<MouseButton>(&output)) {
        return describe(*click);
    }
    return describe(std::get<PadOutput>(output));
}

bool removes(const ChordOutput& output) noexcept {
    const auto* buttons = std::get_if<PadOutput>(&output);
    return buttons != nullptr && buttons->empty();
}

ButtonOutput ButtonMap::output(Button button) const {
    const auto found = buttons_.find(button);
    return found == buttons_.end() ? ButtonOutput{PadOutput{button}} : found->second;
}

std::map<Button, GyroMouse> ButtonMap::gyroMice() const {
    std::map<Button, GyroMouse> mice;
    for (const auto& [button, output] : buttons_) {
        if (const auto* gyro = std::get_if<GyroMouse>(&output)) {
            mice.emplace(button, *gyro);
        }
    }
    return mice;
}

std::map<Button, MouseButton> ButtonMap::clicks() const {
    std::map<Button, MouseButton> clicks;
    for (const auto& [button, output] : buttons_) {
        if (const auto* click = std::get_if<MouseButton>(&output)) {
            clicks.emplace(button, *click);
        }
    }
    return clicks;
}

std::map<PadChord, MouseButton> ButtonMap::chordClicks() const {
    std::map<PadChord, MouseButton> clicks;
    for (const ChordMapping& mapping : chords_) {
        if (const auto* click = std::get_if<MouseButton>(&mapping.output)) {
            clicks.emplace(mapping.chord, *click);
        }
    }
    return clicks;
}

std::map<Button, Action> ButtonMap::actions() const {
    std::map<Button, Action> actions;
    for (const auto& [button, output] : buttons_) {
        if (const auto* action = std::get_if<Action>(&output);
            action != nullptr && *action != Action::GuideToGame) {
            actions.emplace(button, *action);
        }
    }
    return actions;
}

StickOutput ButtonMap::stick(gamepad::Stick stick) const {
    const auto found = sticks_.find(stick);
    return found == sticks_.end() ? StickOutput{} : found->second;
}

std::map<gamepad::Stick, StickMouse> ButtonMap::stickMice() const {
    std::map<gamepad::Stick, StickMouse> mice;
    for (const auto& [stick, output] : sticks_) {
        if (output) {
            mice.emplace(stick, *output);
        }
    }
    return mice;
}

const ChordOutput* ButtonMap::chord(const PadChord& chord) const {
    const auto found = std::ranges::find(chords_, chord, &ChordMapping::chord);
    return found == chords_.end() ? nullptr : &found->output;
}

std::string ButtonMap::setButton(Button button, ButtonOutput output) {
    if (!mappable(button)) {
        return buttonLabel(button) + " is " OPENSU_DISPLAY_NAME "'s and cannot be mapped";
    }
    if (std::string refused = std::visit(
            [](const auto& value) {
                return refusal(value);
            },
            output);
        !refused.empty()) {
        return refused;
    }
    buttons_.insert_or_assign(button, std::move(output));
    return {};
}

void ButtonMap::clearButton(Button button) {
    buttons_.erase(button);
}

std::string ButtonMap::setStick(gamepad::Stick stick, StickOutput output) {
    if (output) {
        if (std::string refused = speedRefusal(output->speed); !refused.empty()) {
            return refused;
        }
    }
    sticks_.insert_or_assign(stick, output);
    return {};
}

void ButtonMap::clearStick(gamepad::Stick stick) {
    sticks_.erase(stick);
}

std::string ButtonMap::setChord(const PadChord& chord, ChordOutput output) {
    const bool holds = chord.modifier == Button::Guide || mappable(chord.modifier);
    if (chord.modifier == chord.trigger || !holds || !mappable(chord.trigger)) {
        return "hold a button and press another; Guide can only be the one held";
    }
    if (const auto* action = std::get_if<Action>(&output); action != nullptr) {
        if (!takesPadChord(*action)) {
            return std::string{label(*action)} + " cannot be a chord";
        }
    } else if (const auto* combo = std::get_if<Combo>(&output); combo != nullptr) {
        if (std::string refused = refusal(*combo); !refused.empty()) {
            return refused;
        }
    } else if (const auto* buttons = std::get_if<PadOutput>(&output); buttons != nullptr) {
        if (std::string refused = refusal(*buttons); !refused.empty()) {
            return refused;
        }
    }
    const auto found = std::ranges::find(chords_, chord, &ChordMapping::chord);
    if (found != chords_.end()) {
        found->output = std::move(output);
    } else {
        chords_.push_back(ChordMapping{chord, std::move(output)});
    }
    return {};
}

void ButtonMap::removeChord(const PadChord& chord) {
    std::erase_if(chords_, [&chord](const ChordMapping& mapping) {
        return mapping.chord == chord;
    });
}

void ButtonMap::blockChord(const PadChord& chord) {
    removeChord(chord);
    chords_.push_back(ChordMapping{chord, PadOutput{}});
}

void ButtonMap::overlay(const ButtonMap& over) {
    for (const auto& [button, output] : over.buttons_) {
        buttons_.insert_or_assign(button, output);
    }
    for (const auto& [stick, output] : over.sticks_) {
        sticks_.insert_or_assign(stick, output);
    }
    for (const ChordMapping& mapping : over.chords_) {
        const auto found = std::ranges::find(chords_, mapping.chord, &ChordMapping::chord);
        if (found != chords_.end()) {
            found->output = mapping.output;
        } else {
            chords_.push_back(mapping);
        }
    }
}

void ButtonMap::dropBlocks() {
    std::erase_if(chords_, [](const ChordMapping& mapping) {
        return removes(mapping.output);
    });
}

void ButtonMap::dropMouse() {
    std::erase_if(buttons_, [](const auto& entry) {
        return std::holds_alternative<MouseButton>(entry.second);
    });
    std::erase_if(sticks_, [](const auto& entry) {
        return entry.second.has_value();
    });
}

ButtonMap mouseGamePreset() {
    ButtonMap preset;
    // None of these can be refused: L1 and R1 are mappable and the speed is the default one.
    static_cast<void>(preset.setStick(gamepad::Stick::Left, StickMouse{}));
    static_cast<void>(preset.setButton(Button::R1, MouseButton::Left));
    static_cast<void>(preset.setButton(Button::L1, MouseButton::Right));
    return preset;
}

gamepad::ForwardMap forwardMap(const ButtonMap& map, const Shortcuts& shell) {
    gamepad::ForwardMap forward;
    for (const auto& [button, output] : map.buttons()) {
        if (const auto* combo = std::get_if<Combo>(&output)) {
            forward.buttons[button] = {};
            forward.keys[button] = keyCodes(*combo);
        } else if (std::holds_alternative<GyroMouse>(output) ||
                   std::holds_alternative<MouseButton>(output)) {
            forward.buttons[button] = {};
        } else if (const auto* action = std::get_if<Action>(&output)) {
            forward.buttons[button] =
                *action == Action::GuideToGame ? PadOutput{Button::Guide} : PadOutput{};
        } else {
            forward.buttons[button] = std::get<PadOutput>(output);
        }
    }
    for (const auto& [stick, mouse] : map.stickMice()) {
        forward.stilled.insert(stick);
    }
    for (const ChordMapping& mapping : map.chords()) {
        if (shell.actionFor(mapping.chord)) {
            continue;
        }
        if (const auto* buttons = std::get_if<PadOutput>(&mapping.output)) {
            forward.chords[mapping.chord] = *buttons;
        } else if (const auto* combo = std::get_if<Combo>(&mapping.output)) {
            forward.chordKeys[mapping.chord] = keyCodes(*combo);
        }
    }
    for (const PadChord& guide : shell.chordsOf(Action::GuideToGame)) {
        forward.chords[guide] = {gamepad::Button::Guide};
    }
    return forward;
}

} // namespace opensu::input
