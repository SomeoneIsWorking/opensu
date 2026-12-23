// power_governor — the sustained power limit that follows what a game needs: raised while the chip
// draws all it may, lowered to just above the draw while it leaves some, and backed off near a
// temperature the player set. It only works out the next limit; its caller puts it in force.
#pragma once

#include <optional>

#include "performance_sensors.hpp"

namespace opensu::host {

/// The sustained limits a machine takes.
struct PowerRange {
    int lowest{};
    int highest{};

    bool operator==(const PowerRange&) const = default;
};

/// The limit to hold after `watts`, from one `reading`, within `range`. `celsius` is the warmest the
/// processor may get, or nothing for no such limit. A machine without a power sensor stays at the
/// most of `range` unless it is too warm.
[[nodiscard]] int governedWatts(const PerformanceReading& reading, int watts, PowerRange range,
                                std::optional<int> celsius);

} // namespace opensu::host
