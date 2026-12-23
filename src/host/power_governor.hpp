// power_governor — the sustained power limit that follows what a game needs: raised while the chip
// draws all it may, lowered to just above the draw while it leaves some, and backed off near a
// temperature the player set; and the heat limit every profile is under. It only works out the next
// limit; its caller puts it in force.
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

/// The limit to hold after `watts`, from one `reading`, within `range`. `celsius` is the warmest
/// the processor may get, or nothing for no such limit. A machine without a power sensor stays at
/// the most of `range` unless it is too warm.
[[nodiscard]] int governedWatts(const PerformanceReading& reading, int watts, PowerRange range,
                                std::optional<int> celsius);

/// The most the chip may take after `now`, so it gets no warmer than `celsius`, for a profile that
/// gives it `most` within `range`. 0 for no such cap, before (`now`) and after: down fast when it
/// is far too warm, up a watt at a time once it has cooled. Without a temperature, `now` stays.
[[nodiscard]] int cooledWatts(const PerformanceReading& reading, int now, int most,
                              PowerRange range, int celsius);

} // namespace opensu::host
