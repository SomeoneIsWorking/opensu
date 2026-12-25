// keyboard_language — the language the on-screen keyboard has until the player picks one.
#pragma once

#include "input/keyboard_style.hpp"

namespace opensu::ui {

/// The first of the system's preferred languages there are letters for, Turkish for English in Turkey;
/// English for none.
[[nodiscard]] input::KeyboardLanguage systemKeyboardLanguage();

} // namespace opensu::ui
