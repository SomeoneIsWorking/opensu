#include "edge_swipe.hpp"

#include <cmath>

namespace paintedwall::input {

bool EdgeSwipe::feed(std::span<const touch::Finger> fingers, float dp) {
    bool swiped = false;
    for (const touch::Finger& finger : fingers) {
        if (finger.phase == touch::Finger::Phase::Down) {
            if (finger.x < edgeSwipeStartDp * dp) {
                starts_[finger.id] = finger;
            }
            continue;
        }
        const auto start = starts_.find(finger.id);
        if (start == starts_.end()) {
            continue;
        }
        if (finger.phase == touch::Finger::Phase::Up) {
            starts_.erase(start);
            continue;
        }
        const float across = finger.x - start->second.x;
        if (across >= edgeSwipeTravelDp * dp && across > std::abs(finger.y - start->second.y)) {
            starts_.erase(start);
            swiped = true;
        }
    }
    return swiped;
}

} // namespace paintedwall::input
