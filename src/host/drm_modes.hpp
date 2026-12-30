// drm_modes — the modes of the screen on a DRM connector, asked of its card.
#pragma once

#include <filesystem>
#include <vector>

#include "screen_mode.hpp"

namespace opensu::host {

/// The modes the kernel has for the screen on `connector`, a folder of `/sys/class/drm`
/// (`card1-DP-2`), the largest and fastest first; empty when they cannot be read. The sizes in its
/// `modes` file come without their rates, so this asks the card under `devices` (`/dev/dri`).
[[nodiscard]] std::vector<ScreenMode> modesOf(const std::filesystem::path& connector,
                                              const std::filesystem::path& devices = "/dev/dri");

} // namespace opensu::host
