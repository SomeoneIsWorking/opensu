#include "idle_times.hpp"

#include <algorithm>

namespace opensu::app {

int offeredTime(std::span<const int> offered, int saved) {
    if (saved == 0) {
        return 0;
    }
    const std::span<const int> times = offered.first(offered.size() - 1);
    const auto found = std::ranges::find_if(times, [saved](int minutes) {
        return minutes >= saved;
    });
    return found == times.end() ? times.back() : *found;
}

std::string idleGameLabel(int minutes) {
    if (minutes == 0) {
        return "Off";
    }
    if (minutes < 60) {
        return "After " + std::to_string(minutes) + " minutes";
    }
    return minutes == 60 ? "After an hour" : "After " + std::to_string(minutes / 60) + " hours";
}

} // namespace opensu::app
