// virtual_keyboard — a uinput keyboard that sends the keys a game's mapping gives its buttons, read
// by the compositor as any keyboard is. Marked as openSU's own, so it is never read as a pad.
#pragma once

#include <string_view>
#include <vector>

#include "pad_translator.hpp"

namespace opensu::gamepad {

class VirtualKeyboard {
  public:
    static constexpr std::string_view name{OPENSU_DISPLAY_NAME " keyboard"};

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

} // namespace opensu::gamepad
