// virtual_keyboard — a uinput keyboard that sends the keys a game's mapping gives its buttons, read
// by the compositor as any keyboard is. Marked as Painted Wall's own, so it is never read as a pad.
#pragma once

#include <string_view>
#include <vector>

#include "pad_translator.hpp"

namespace paintedwall::gamepad {

class VirtualKeyboard {
  public:
    static constexpr std::string_view name{"Painted Wall keyboard"};

    /// Creates the device; throws std::system_error when uinput is unavailable.
    VirtualKeyboard();
    VirtualKeyboard(const VirtualKeyboard&) = delete;
    VirtualKeyboard& operator=(const VirtualKeyboard&) = delete;
    ~VirtualKeyboard();

    /// Writes key events and their reports as the keyboard's input.
    void write(const std::vector<PadEvent>& events);

  private:
    int fd_{-1};
};

} // namespace paintedwall::gamepad
