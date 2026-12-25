// What the pad's buttons do on the keyboard alone, with no field behind it: the wheel's petal
// faces and its centred-stick buttons, the grid's B, Start and Select, and its settings. Links the
// keyboard library only, as the input method does.
#include "keyboard_buttons.hpp"

#include <cstdio>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu::ui;
using opensu::gamepad::Button;
using opensu::input::KeyboardStyle;
using opensu::test::expect;

void theWheelTypesAndLeaves() {
    OnScreenKeyboard keyboard;
    keyboard.open(false);
    keyboard.stick(Direction::Up, true);
    const ButtonPress typed = pressButton(keyboard, Button::A, true);
    expect(typed.key.typed == daisyCharacter(DaisySet::Letters, 0, DaisyFace::A,
                                             opensu::input::KeyboardLanguage::English),
           "A types the picked petal's A character");
    keyboard.stick(Direction::Up, false);
    expect(pressButton(keyboard, Button::A, true).key.paste, "with no petal A pastes");
    expect(pressButton(keyboard, Button::B, false).close, "and B closes");
    expect(pressButton(keyboard, Button::X, false).key.erase, "X deletes");
    expect(pressButton(keyboard, Button::Down, false).leave == false, "Down leaves the field");
    expect(pressButton(keyboard, Button::Left, false).caret == true, "Left moves the caret");
    const ButtonPress set = pressButton(keyboard, Button::R2, false);
    expect(set.moved && keyboard.set() != DaisySet::Letters, "RT steps the set");
}

void theGridClosesOnAnEmptyLine() {
    OnScreenKeyboard keyboard;
    keyboard.setStyle(KeyboardStyle::Regular);
    keyboard.open(false);
    expect(pressButton(keyboard, Button::B, false).key.erase, "B deletes a character");
    expect(pressButton(keyboard, Button::B, true).close, "and closes on an empty line");
    expect(pressButton(keyboard, Button::Start, false).key.done, "Start is Done");
    expect(pressButton(keyboard, Button::Select, false).clear, "Select clears");
    expect(pressButton(keyboard, Button::Right, false).moved, "the D-pad walks the keys");
}

void theSettingsTakeTheButtons() {
    for (const KeyboardStyle style : opensu::input::allKeyboardStyles) {
        OnScreenKeyboard keyboard;
        keyboard.setStyle(style);
        keyboard.open(false);
        keyboard.stick(Direction::Up, true);
        expect(pressButton(keyboard, Button::R3, false).settings && keyboard.settingsOpen() &&
                   !keyboard.petal(),
               "R3 opens the settings on either style, letting the petal go");
        const ButtonPress grown = pressButton(keyboard, Button::Right, false);
        expect(grown.chosen && !grown.caret && keyboard.size() == 110, "Right makes it larger");
        expect(pressButton(keyboard, Button::Left, false).chosen && keyboard.size() == 100,
               "and Left smaller");
        for (const Button button : {Button::X, Button::Y, Button::Select, Button::L1, Button::A}) {
            const ButtonPress press = pressButton(keyboard, button, false);
            expect(press.key.typed.empty() && !press.key.erase && !press.key.paste &&
                       !press.clear && !press.chosen,
                   "no button types, deletes or clears behind the settings");
        }
        for (const Button button : {Button::B, Button::Start, Button::R3}) {
            const ButtonPress press = pressButton(keyboard, button, true);
            expect(press.settings && !press.close && !press.key.done && !keyboard.settingsOpen() &&
                       keyboard.isOpen(),
                   "B, Start and R3 close the settings and leave the keyboard up");
            static_cast<void>(pressButton(keyboard, Button::R3, true));
        }
    }
}

void theSettingsSwitchTheStyle() {
    OnScreenKeyboard keyboard;
    keyboard.open(false);
    static_cast<void>(pressButton(keyboard, Button::R3, false));
    expect(pressButton(keyboard, Button::Down, false).moved &&
               keyboard.settingsRow() == KeyboardSettingsRow::Style,
           "Down goes to the layout");
    expect(pressButton(keyboard, Button::A, false).chosen &&
               keyboard.style() == KeyboardStyle::Regular && keyboard.settingsOpen(),
           "A switches to the grid at once, the settings staying open");
    expect(!pressButton(keyboard, Button::Right, false).chosen, "Right is the grid already");
    expect(pressButton(keyboard, Button::Left, false).chosen &&
               keyboard.style() == KeyboardStyle::DaisyWheel,
           "Left is the daisy wheel");
    expect(pressSettings(keyboard, KeyboardSettingsPart::Regular).chosen &&
               keyboard.choice().style == KeyboardStyle::Regular,
           "a tap on the grid picks it, and it is the choice to keep");
    expect(pressButton(keyboard, Button::Down, false).moved &&
               pressButton(keyboard, Button::A, false).chosen &&
               keyboard.choice().language == opensu::input::KeyboardLanguage::Turkish &&
               !pressButton(keyboard, Button::Right, false).chosen &&
               !pressButton(keyboard, Button::Down, false).moved,
           "below it the language, which A and the sides switch");
    static_cast<void>(pressButton(keyboard, Button::B, false));
    keyboard.close();
    keyboard.open(false);
    expect(keyboard.style() == KeyboardStyle::Regular && !keyboard.settingsOpen(),
           "the next field opens on the grid, without its settings");
}

} // namespace

int main() try {
    theWheelTypesAndLeaves();
    theGridClosesOnAnEmptyLine();
    theSettingsTakeTheButtons();
    theSettingsSwitchTheStyle();
    std::printf("keyboard_buttons: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
