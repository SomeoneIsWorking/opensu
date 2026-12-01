// size_text — a size in bytes as the player reads it, the one rule every screen uses.
#pragma once

#include <cstdint>
#include <string>

namespace paintedwall::ui {

/// `bytes` in decimal steps, so each unit is what its name says, as Steam and the desktop's file
/// managers show sizes: "[quote removed]", "512 B".
[[nodiscard]] std::string sizeText(std::uint64_t bytes);

} // namespace paintedwall::ui
