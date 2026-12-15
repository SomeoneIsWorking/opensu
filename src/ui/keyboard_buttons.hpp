// keyboard_buttons — what a pad button does on the on-screen keyboard, with no field or screen
// behind it: the keys it presses (`KeyPress`), the caret, closing, clearing, leaving the field and
// the set and focus steps. The shell (`app::KeyboardPad`) and the input method
// (`opensu-input-method`) each apply the result to what they type into.
//
// Regular grid: the D-pad walks the keys, A presses the focused key, B deletes and closes when the
// line is empty, X toggles capitals, Y types a space. Daisy wheel: with a petal picked A, B, X and
// Y type its characters; with none, A pastes, B closes, X deletes, Y types a space, D-pad Up and
// Down leave the field and Left and Right move the caret. LB deletes and RB types a space, LT and
// RT step the set. Either way Start is Done and Select clears the line.
#pragma once

#include <optional>

#include "gamepad/event.hpp"
#include "on_screen_keyboard.hpp"

namespace opensu::ui {

struct ButtonPress {
    KeyPress key;
    /// The caret moves a character: to the left when true.
    std::optional<bool> caret;
    /// B: the keyboard closes.
    bool close{false};
    /// Select: the line is cleared.
    bool clear{false};
    /// D-pad Up (true) or Down on the wheel with no petal: the focus leaves the field.
    std::optional<bool> leave;
    /// The key focus or the set moved, which a sound marks.
    bool moved{false};
};

/// What `button` does on `keyboard`, whose line holds nothing when `empty`.
[[nodiscard]] ButtonPress pressButton(OnScreenKeyboard& keyboard, gamepad::Button button,
                                      bool empty);

} // namespace opensu::ui
