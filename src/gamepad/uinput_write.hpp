// uinput_write — writes events to a uinput device's descriptor as its input, for the virtual pad
// and the virtual keyboard alike.
#pragma once

#include <vector>

#include "pad_translator.hpp"

namespace paintedwall::gamepad {

/// Writes `events` to uinput descriptor `fd`; throws std::system_error when uinput refuses them.
void writeUinput(int fd, const std::vector<PadEvent>& events);

} // namespace paintedwall::gamepad
