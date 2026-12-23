// prompts — what decides the caps and glyphs the prompts show: the device the player last used,
// the shortcut table that names the keys and whether face buttons show by position.
#pragma once

#include "last_device.hpp"
#include "shortcuts.hpp"

namespace opensu::input {

struct Prompts {
    LastDevice device;
    Shortcuts shortcuts;
    /// Whether A, B, X and Y draw as where they sit on the pad instead of their letters.
    bool facePositions{false};
};

} // namespace opensu::input
