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
/// Over the warmest allowed by more than this, the chip is not given long to answer.
constexpr int farCelsius = 5;
/// The most a hot chip loses in one step.
constexpr int dropWatts = 10;
/// How long the chip takes to show what a new limit does to it, and how long when it is far over.
constexpr std::chrono::seconds answer{12};
constexpr std::chrono::seconds farAnswer{4};
/// A shorter warm spell is a spike, as a loading game makes, not a warm chip.
constexpr std::chrono::seconds hotFor{4};
/// Under the warmest allowed by this much, there is room for more than a watt.
constexpr int roomyCelsius = 8;
/// How long it stays cool before it gets more, and how long with that much room.
constexpr std::chrono::seconds coolFor{20};
constexpr std::chrono::seconds roomyFor{6};
/// What it gets back in one step with that much room.
constexpr int returnWatts = 3;

std::optional<int> warmestOf(const PerformanceReading& reading) {
    if (!reading.cpuCelsius && !reading.gpuCelsius) {
        return std::nullopt;
    }
    return std::max(reading.cpuCelsius.value_or(0), reading.gpuCelsius.value_or(0));
}

} // namespace

int profileWatts(const std::string& profile, int minWatts, int maxWatts) {
    const int watts = profile == "quiet"        ? maxWatts / 3
                      : profile == "balanced"   ? maxWatts / 2
                      : profile == balancedPlus ? maxWatts * 3 / 4
                                                : maxWatts;
    return std::clamp(watts, minWatts, maxWatts);
}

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

void HeatLimit::hold(int watts, TimePoint now) {
    watts_ = watts;
    changed_ = now;
    hotSince_.reset();
    coolSince_.reset();
}

int HeatLimit::next(const PerformanceReading& reading, const Bounds& bounds, TimePoint now) {
    const std::optional<int> warmest = warmestOf(reading);
    if (!warmest) {
        return watts_;
    }
    const int limit = watts_ != 0 ? watts_ : bounds.sustained;
    const int draw = reading.packageWatts.value_or(limit);
    if (*warmest > bounds.celsius) {
        coolSince_.reset();
        hotSince_ = hotSince_.value_or(now);
        const int over = *warmest - bounds.celsius;
        // One that is not far over and cools already is given the time to.
        const bool hurry = over > farCelsius && (*warmest >= celsiusThen_ || over > 2 * farCelsius);
        const bool answered = !changed_ || now - *changed_ >= (hurry ? farAnswer : answer);
        if (answered && now - *hotSince_ >= hotFor) {
            celsiusThen_ = *warmest;
            const int from = watts_ != 0 ? std::min(watts_, draw) : draw;
            const int to = from - std::clamp(over * 2 / 3, coolWatts, dropWatts);
            // The boosts go first, and what the profile gives for good only once they are gone.
            hold(std::max(to, from > bounds.sustained ? bounds.sustained : bounds.lowest), now);
        }
        return watts_;
    }
    hotSince_.reset();
    if (watts_ == 0 || *warmest > bounds.celsius - nearCelsius) {
        coolSince_.reset();
        return watts_;
    }
    coolSince_ = coolSince_.value_or(now);
    const bool roomy = *warmest <= bounds.celsius - roomyCelsius;
    if (now - *coolSince_ < (roomy ? roomyFor : coolFor)) {
        return watts_;
    }
    if (draw >= watts_ - 1) {
        hold(watts_ + (roomy ? returnWatts : 1), now);
    } else if (draw < std::min(watts_, bounds.sustained) - roomWatts) {
        // The game leaves some of what it may have: nothing is held back.
        hold(0, now);
    }
    return watts_;
}

} // namespace opensu::host
