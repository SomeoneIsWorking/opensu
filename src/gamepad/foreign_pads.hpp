// foreign_pads — the USB ids of the machine's own input devices, for a hidden run: it reads none
// of them, and its games may be shown none of them.
#pragma once

#include <filesystem>
#include <vector>

#include "virtual_pad.hpp"

namespace opensu::gamepad {

/// The ids of every input device under `inputClass` now, but those marked
/// `EvdevDevice::leftAlonePhys`, which a run made for its game.
[[nodiscard]] std::vector<VirtualPad::UsbId>
foreignUsbIds(const std::filesystem::path& inputClass = "/sys/class/input");

} // namespace opensu::gamepad
