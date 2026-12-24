// output — a display's size and refresh rate, as SDL reads it.
#pragma once

#include <cstdint>
#include <optional>

namespace opensu::display {

/// A display's mode in pixels, whatever the desktop's scale.
struct Output {
    int width{0};
    int height{0};
    /// Zero or negative leaves the refresh rate to whoever shows it.
    int refreshHz{0};

    bool operator==(const Output&) const = default;
};

/// The size in pixels and refresh rate of SDL display `display`, with SDL's video already up.
/// Nothing when SDL cannot read its mode, which is logged once until it can again.
[[nodiscard]] std::optional<Output> displayOutput(std::uint32_t display);

} // namespace opensu::display
