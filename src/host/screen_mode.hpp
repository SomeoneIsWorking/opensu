// screen_mode — a size and rate a screen can be driven at, and the ones a DRM connector's screen
// has.
#pragma once

#include <compare>
#include <optional>
#include <string>
#include <string_view>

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

} // namespace opensu::host
