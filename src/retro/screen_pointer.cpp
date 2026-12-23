#include "screen_pointer.hpp"

#include <algorithm>
#include <cmath>

#include <libretro.h>

namespace opensu::retro {
namespace {

constexpr float farthest = 0x7fff;

/// `at` along an edge of the picture from `start`, `length` long, as a core reads it.
std::int16_t along(float at, float start, float length) {
    if (length <= 0.0F) {
        return 0;
    }
    const float share = std::clamp((at - start) / length, 0.0F, 1.0F);
    return static_cast<std::int16_t>(std::lround((share * 2.0F - 1.0F) * farthest));
}

} // namespace

void ScreenPointer::take(const touch::Finger& finger) {
    const auto known = std::ranges::find_if(points_, [&finger](const Point& point) {
        return point.finger == finger.id && !point.lifted;
    });
    switch (finger.phase) {
    case touch::Finger::Phase::Down:
        if (known == points_.end() && picture_.contains(finger.x, finger.y)) {
            points_.push_back(Point{.finger = finger.id, .x = finger.x, .y = finger.y});
        }
        return;
    case touch::Finger::Phase::Move:
        if (known != points_.end()) {
            known->x = finger.x;
            known->y = finger.y;
        }
        return;
    case touch::Finger::Phase::Up:
        if (known != points_.end()) {
            known->lifted = true;
            std::erase_if(points_, [](const Point& point) {
                return point.lifted && point.read;
            });
        }
        return;
    }
}

void ScreenPointer::release() {
    points_.clear();
}

void ScreenPointer::ran() {
    std::erase_if(points_, [](const Point& point) {
        return point.lifted;
    });
    for (Point& point : points_) {
        point.read = true;
    }
}

std::int16_t ScreenPointer::state(unsigned index, unsigned id) const {
    if (id == RETRO_DEVICE_ID_POINTER_COUNT) {
        return static_cast<std::int16_t>(points_.size());
    }
    if (index >= points_.size()) {
        return 0;
    }
    const Point& point = points_[index];
    switch (id) {
    case RETRO_DEVICE_ID_POINTER_X:
        return along(point.x, picture_.x, picture_.width);
    case RETRO_DEVICE_ID_POINTER_Y:
        return along(point.y, picture_.y, picture_.height);
    case RETRO_DEVICE_ID_POINTER_PRESSED:
        return 1;
    default:
        return 0;
    }
}

} // namespace opensu::retro
