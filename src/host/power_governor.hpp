// power_governor — the power limits' sums: the one each profile gives, the sustained limit that
// follows what a game needs (raised while the chip draws all it may, lowered to just above the draw
// while it leaves some, and backed off near a temperature the player set), and the heat limit every
// profile is under. It only works out limits; its caller puts them in force. Built on every system
// for the shell's power rows, though only Linux has a machine to hold them.
#pragma once

#include <chrono>
#include <optional>
#include <string>

#include "performance_sensors.hpp"

namespace opensu::host {

/// The sustained limits a machine takes.
struct PowerRange {
    int lowest{};
    int highest{};

    bool operator==(const PowerRange&) const = default;
};

/// The step between balanced and performance, by the kernel's name for such a one.
inline constexpr const char* balancedPlus = "balanced-performance";

/// The power limit `profile` gives within `minWatts`..`maxWatts`: a third of the most for quiet,
/// half for balanced, three quarters for `balancedPlus`, all of it for performance.
[[nodiscard]] int profileWatts(const std::string& profile, int minWatts, int maxWatts);

/// The limit to hold after `watts`, from one `reading`, within `range`. `celsius` is the warmest
/// the processor may get, or nothing for no such limit. A machine without a power sensor stays at
/// the most of `range` unless it is too warm.
[[nodiscard]] int governedWatts(const PerformanceReading& reading, int watts, PowerRange range,
                                std::optional<int> celsius);

/// Keeps the chip no warmer than a temperature, by the most it may draw. A chip answers a new limit
/// over some seconds, and a written limit starts its short boost afresh, so each step waits for
/// the one before it to show and a limit that keeps the chip near the temperature is left alone.
class HeatLimit final {
  public:
    using TimePoint = std::chrono::steady_clock::time_point;

    struct Bounds {
        /// The warmest the chip may get.
        int celsius{};
        /// What its profile lets it draw for good.
        int sustained{};
        /// The least it can be held to.
        int lowest{};
    };

    /// The most the chip may draw from `now` on, from one `reading`; 0 while nothing holds it.
    /// Without a temperature nothing changes.
    int next(const PerformanceReading& reading, const Bounds& bounds, TimePoint now);
    [[nodiscard]] int watts() const noexcept {
        return watts_;
    }

  private:
    void hold(int watts, TimePoint now);

    int watts_{0};
    std::optional<TimePoint> changed_;
    /// How warm it was when it was last held down.
    int celsiusThen_{0};
    /// Since when every reading was over the temperature, or well under it.
    std::optional<TimePoint> hotSince_;
    std::optional<TimePoint> coolSince_;
};

} // namespace opensu::host
