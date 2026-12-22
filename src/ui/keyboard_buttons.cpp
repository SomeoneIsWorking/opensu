#include "keyboard_buttons.hpp"

namespace opensu::ui {
namespace {

using gamepad::Button;

/// The face a face button types on a petal.
std::optional<DaisyFace> faceOf(Button button) noexcept {
    switch (button) {
    case Button::A:
        return DaisyFace::A;
    case Button::B:
        return DaisyFace::B;
    case Button::X:
        return DaisyFace::X;
    case Button::Y:
        return DaisyFace::Y;
    default:
        return std::nullopt;
    }
}

std::optional<Direction> directionOf(Button button) noexcept {
    switch (button) {
    case Button::Up:
        return Direction::Up;
    case Button::Down:
        return Direction::Down;
    case Button::Left:
        return Direction::Left;
    case Button::Right:
        return Direction::Right;
    default:
        return std::nullopt;
    }
}

ButtonPress onGrid(OnScreenKeyboard& keyboard, Button button, bool empty) {
    ButtonPress press;
    if (const std::optional<Direction> direction = directionOf(button)) {
        press.moved = keyboard.move(*direction);
        return press;
    }
    switch (button) {
    case Button::A:
        press.key = keyboard.press();
        break;
    case Button::B:
        // A character at a time; with none left B closes the keyboard.
        press.close = empty;
        press.key.erase = !empty;
        break;
    case Button::X:
        keyboard.toggleShift();
        break;
    case Button::Y:
        press.key.typed = " ";
        break;
    default:
        break;
    }
    return press;
}

ButtonPress onWheel(OnScreenKeyboard& keyboard, Button button) {
    ButtonPress press;
    if (const std::optional<DaisyFace> face = faceOf(button)) {
        // A clicked character is typed by the A the pointer presses.
        if (*face == DaisyFace::A && keyboard.pointed()) {
            press.key = keyboard.press();
            return press;
        }
        if (keyboard.petal()) {
            press.key.typed = keyboard.typeFace(*face);
            return press;
        }
    }
    switch (button) {
    case Button::Up:
    case Button::Down:
        press.leave = button == Button::Up;
        break;
    case Button::Left:
    case Button::Right:
        press.caret = button == Button::Left;
        break;
    case Button::A:
        press.key.paste = true;
        break;
    case Button::B:
        press.close = true;
        break;
    case Button::X:
    case Button::L1:
        press.key.erase = true;
        break;
    case Button::Y:
    case Button::R1:
        press.key.typed = " ";
        break;
    case Button::L2:
    case Button::R2:
        keyboard.cycleSet(button == Button::L2 ? -1 : 1);
        press.moved = true;
        break;
    default:
        break;
    }
    return press;
}

ButtonPress onSettings(OnScreenKeyboard& keyboard, Button button) {
    const bool size = keyboard.settingsRow() == KeyboardSettingsRow::Size;
    ButtonPress press;
    switch (button) {
    case Button::Up:
        press.moved = keyboard.focusSettingsRow(KeyboardSettingsRow::Size);
        break;
    case Button::Down:
        press.moved = keyboard.focusSettingsRow(KeyboardSettingsRow::Style);
        break;
    case Button::Left:
        return pressSettings(keyboard, size ? KeyboardSettingsPart::Smaller
                                            : KeyboardSettingsPart::DaisyWheel);
    case Button::Right:
        return pressSettings(keyboard,
                             size ? KeyboardSettingsPart::Larger : KeyboardSettingsPart::Regular);
    case Button::A:
        if (!size) {
            return pressSettings(keyboard, keyboard.style() == input::KeyboardStyle::DaisyWheel
                                               ? KeyboardSettingsPart::Regular
                                               : KeyboardSettingsPart::DaisyWheel);
        }
        break;
    case Button::B:
    case Button::Start:
    case Button::R3:
        return pressSettings(keyboard, KeyboardSettingsPart::Toggle);
    default:
        break;
    }
    return press;
}

} // namespace

ButtonPress pressSettings(OnScreenKeyboard& keyboard, KeyboardSettingsPart part) {
    ButtonPress press;
    switch (part) {
    case KeyboardSettingsPart::Toggle:
        if (keyboard.settingsOpen()) {
            keyboard.closeSettings();
        } else {
            keyboard.openSettings();
        }
        press.settings = true;
        break;
    case KeyboardSettingsPart::Smaller:
    case KeyboardSettingsPart::Larger:
        press.moved = keyboard.focusSettingsRow(KeyboardSettingsRow::Size);
        press.chosen = keyboard.resize(part == KeyboardSettingsPart::Smaller ? -1 : 1);
        break;
    case KeyboardSettingsPart::DaisyWheel:
    case KeyboardSettingsPart::Regular:
        press.moved = keyboard.focusSettingsRow(KeyboardSettingsRow::Style);
        press.chosen = keyboard.restyle(part == KeyboardSettingsPart::DaisyWheel
                                            ? input::KeyboardStyle::DaisyWheel
                                            : input::KeyboardStyle::Regular);
        break;
    }
    return press;
}

ButtonPress pressButton(OnScreenKeyboard& keyboard, Button button, bool empty) {
    if (keyboard.settingsOpen()) {
        return onSettings(keyboard, button);
    }
    if (button == Button::R3) {
        return pressSettings(keyboard, KeyboardSettingsPart::Toggle);
    }
    if (button == Button::Start) {
        ButtonPress press;
        press.key.done = true;
        return press;
    }
    if (button == Button::Select) {
        ButtonPress press;
        press.clear = true;
        return press;
    }
    if (keyboard.style() == input::KeyboardStyle::DaisyWheel) {
        return onWheel(keyboard, button);
    }
    return onGrid(keyboard, button, empty);
}

} // namespace opensu::ui
