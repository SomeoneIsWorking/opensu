// output — a display's size and refresh rate, as SDL reads it.
#pragma once

#include <cstdint>
#include <optional>

namespace opensu::display {

/// A display's mode.
struct Output {
    int width{0};
    int height{0};
    /// Zero or negative leaves the refresh rate to whoever shows it.
    int refreshHz{0};
    /// Pixels per unit of `width` and `height`: above 1 where a scaled Wayland desktop gives its
    /// modes in its own units (1920x1080 pixels at 150% is 1280x720).
    float density{1.0F};
};

/// The size, refresh rate and density of SDL display `display`, with SDL's video already up.
/// Nothing when SDL cannot read its mode, which is logged once until it can again.
[[nodiscard]] std::optional<Output> displayOutput(std::uint32_t display);

} // namespace opensu::display
