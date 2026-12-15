// What the pad's buttons do on the keyboard alone, with no field behind it: the wheel's petal
// faces and its centred-stick buttons, the grid's B, Start and Select. Links the keyboard library
// only, as the input method does.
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
    expect(typed.key.typed == std::string(1, daisyCharacter(DaisySet::Letters, 0, DaisyFace::A)),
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

} // namespace

int main() try {
    theWheelTypesAndLeaves();
    theGridClosesOnAnEmptyLine();
    std::printf("keyboard_buttons: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
