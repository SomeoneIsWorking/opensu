#include "stick_reach.hpp"

#include <algorithm>
#include <cmath>

namespace opensu::gamepad {
namespace {

/// Readings closer to the middle than this say nothing about the edge.
constexpr float nearEdge = 0.5f;
/// How many of the directions must have been near the edge before the weakest is named.
constexpr std::size_t enoughDirections = gateDirections * 3 / 4;

} // namespace

void StickReach::add(std::int32_t stickX, std::int32_t stickY) noexcept {
    const auto full = static_cast<float>(virtualStick.max);
    const float x = std::clamp(static_cast<float>(stickX) / full, -1.0f, 1.0f);
    const float y = std::clamp(static_cast<float>(stickY) / full, -1.0f, 1.0f);
    const float radius = std::hypot(x, y);
    if (radius < nearEdge) {
        return;
    }
    const auto at = static_cast<std::size_t>(std::lround(gateDirectionOf(x, y))) % gateDirections;
    reach_[at] = std::max(reach_[at], radius);
}

void StickReach::clear() noexcept {
    reach_ = {};
}

std::optional<StickReach::Weakest> StickReach::weakest() const noexcept {
    const auto reached = std::ranges::count_if(reach_, [](float reach) {
        return reach > 0.0f;
    });
    if (static_cast<std::size_t>(reached) < enoughDirections) {
        return std::nullopt;
    }
    std::optional<Weakest> least;
    for (std::size_t at = 0; at < gateDirections; ++at) {
        if (reach_[at] > 0.0f && (!least || reach_[at] < least->reach)) {
            least = Weakest{.degrees = 360.0f * static_cast<float>(at) /
                                       static_cast<float>(gateDirections),
                            .reach = reach_[at]};
        }
    }
    return least;
}

} // namespace opensu::gamepad
