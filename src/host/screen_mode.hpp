// screen_mode — a size and rate a screen can be driven at, and the ones a DRM connector's screen
// has.
#pragma once

#include <compare>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::host {

struct ScreenMode {
    int width{0};
    int height{0};
    int hz{0};

    auto operator<=>(const ScreenMode&) const = default;
};

/// "1920 x 1080 at 60 Hz", for the player.
[[nodiscard]] std::string label(const ScreenMode& mode);
/// `1920x1080@60`, for the settings file, and back; nothing for a text that is no mode.
[[nodiscard]] std::string spelling(const ScreenMode& mode);
[[nodiscard]] std::optional<ScreenMode> screenModeSpelled(std::string_view text);

/// The modes the kernel has for the screen on `connector`, a folder of `/sys/class/drm`
/// (`card1-DP-2`), the largest and fastest first; empty when they cannot be read. The sizes in its
/// `modes` file come without their rates, so this asks the card under `devices` (`/dev/dri`).
[[nodiscard]] std::vector<ScreenMode> modesOf(const std::filesystem::path& connector,
                                              const std::filesystem::path& devices = "/dev/dri");

} // namespace opensu::host
