// edge_swipe — a finger dragged in from the window's left edge, which shows the button that opens
// the Guide menu. Pure: fed each frame's fingers in window pixels with the pixels per dp.
#pragma once

#include <cstdint>
#include <map>
#include <span>

#include "touch/touch_surface.hpp"

namespace paintedwall::input {

/// How near the left edge a finger goes down for a swipe in, in dp.
inline constexpr float edgeSwipeStartDp = 16.0F;
/// How far right it then moves, more than up or down, in dp.
inline constexpr float edgeSwipeTravelDp = 40.0F;

class EdgeSwipe {
  public:
    /// Whether one of `fingers`, oldest first, completed a swipe in from the left edge.
    [[nodiscard]] bool feed(std::span<const touch::Finger> fingers, float dp);

  private:
    /// Where each finger that went down at the edge went down.
    std::map<std::uint64_t, touch::Finger> starts_;
};

} // namespace paintedwall::input
