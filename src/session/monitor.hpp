// session — reads the monitor paintedwall is about to cover, or the one its window is on.
#pragma once

#include <optional>

#include "display/output.hpp"

namespace paintedwall::session {

/// The primary monitor's size in pixels and its refresh rate, read through the desktop's Wayland
/// where it has one (Xwayland on a scaled desktop sees the scaled size), else X11. Nothing when
/// there is no display.
[[nodiscard]] std::optional<display::Output> readMonitor();

} // namespace paintedwall::session
