#include "power_governor.hpp"

#include <algorithm>

namespace opensu::host {
namespace {

/// Up fast enough for a loading screen to end in a heavy scene, down in one step to the draw.
constexpr int raiseWatts = 3;
constexpr int coolWatts = 2;
/// Kept free above the draw, so a small rise does not wait for the next reading.
constexpr int roomWatts = 3;
/// Under the warmest allowed by less than this, the limit no longer rises.
constexpr int nearCelsius = 4;
/// Over the warmest allowed by more than this, the limit drops by the larger step.
constexpr int farCelsius = 5;
constexpr int dropWatts = 6;

std::optional<int> warmestOf(const PerformanceReading& reading) {
    if (!reading.cpuCelsius && !reading.gpuCelsius) {
        return std::nullopt;
    }
    return std::max(reading.cpuCelsius.value_or(0), reading.gpuCelsius.value_or(0));
}

} // namespace

int governedWatts(const PerformanceReading& reading, int watts, PowerRange range,
                  std::optional<int> celsius) {
    const int now = std::clamp(watts, range.lowest, range.highest);
    const int warmest = warmestOf(reading).value_or(0);
    if (celsius && warmest > *celsius) {
        return std::max(now - coolWatts, range.lowest);
    }
    const bool warm = celsius && warmest > *celsius - nearCelsius;
    if (!reading.packageWatts) {
        return warm ? now : std::min(now + raiseWatts, range.highest);
    }
    const int draw = *reading.packageWatts;
    if (draw >= now - 1) {
        return warm ? now : std::min(now + raiseWatts, range.highest);
    }
    // Lowered only past twice the room, so a draw that wavers does not move the limit.
    return draw < now - 2 * roomWatts ? std::max(draw + roomWatts, range.lowest) : now;
}

int cooledWatts(const PerformanceReading& reading, int now, int most, PowerRange range,
                int celsius) {
    const std::optional<int> warmest = warmestOf(reading);
    if (!warmest) {
        return now;
    }
    const int cap = now == 0 ? most : std::min(now, most);
    if (*warmest > celsius) {
        const int down = *warmest > celsius + farCelsius ? dropWatts : coolWatts;
        return std::max(cap - down, range.lowest);
    }
    if (now == 0 || *warmest > celsius - nearCelsius) {
        return now;
    }
    return now + 1 >= most ? 0 : now + 1;
}

} // namespace opensu::host
