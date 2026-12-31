// size_text — sizes in bytes and what a download has left, and large counts, as the player reads
// them, the one rule every screen uses.
#pragma once

#include <cstdint>
#include <string>

#include "library/transfer.hpp"

namespace opensu::ui {

/// `bytes` in decimal steps, so each unit is what its name says, as Steam and the desktop's file
/// managers show sizes: "45.2 GB", "512 B".
[[nodiscard]] std::string sizeText(std::uint64_t bytes);

/// "12.3K", "4.5M".
[[nodiscard]] std::string shortCount(std::uint64_t count);

/// "3 min left", "1 h 20 min left".
[[nodiscard]] std::string timeLeftText(int seconds);

/// What `transfer` has moved and how long it has left, "512.0 MB of 3.5 GB  ·  3 min left"; empty
/// while neither is known.
[[nodiscard]] std::string transferText(const library::Transfer& transfer);

} // namespace opensu::ui
