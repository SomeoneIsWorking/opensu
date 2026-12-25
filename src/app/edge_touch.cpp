#include "edge_touch.hpp"

namespace opensu::app {

bool EdgeTouch::shells(const PointerFrame& frame, float band, const touch::Box& keyboard) noexcept {
    // The mouse, or the window holding the pointer, between a finger's events leaves the finger.
    if (!frame.touch) {
        return false;
    }
    bool shells = held_;
    for (const bool down : frame.primary) {
        if (down) {
            held_ = frame.point &&
                    (frame.point->x < band || keyboard.contains(frame.point->x, frame.point->y));
            shells = shells || held_;
        }
    }
    if (!frame.primary.empty() && !frame.primary.back()) {
        held_ = false;
    }
    return shells;
}

} // namespace opensu::app
