#include "gyro_pointer.hpp"

#include <algorithm>
#include <cmath>

namespace opensu::input {
namespace {

/// The turn's axes as `gamepad::Turn` gives them.
constexpr std::size_t pitchAxis = 0;
constexpr std::size_t yawAxis = 1;

} // namespace

std::pair<double, double> gyroCounts(const gamepad::Turn& turn, int speed) noexcept {
    const double scale = gyroMouseCountsPerDegree * static_cast<double>(speed) / 100.0;
    // A turn to the left is positive yaw and a tilt of the top toward the player positive pitch;
    // both move the mouse toward smaller x and y.
    return {-turn.degrees[yawAxis] * scale, -turn.degrees[pitchAxis] * scale};
}

void GyroPointer::bind(std::map<gamepad::Button, GyroMouse> mice) {
    mice_ = std::move(mice);
    std::erase_if(held_, [this](const auto& held) {
        return !mice_.contains(held.second);
    });
    if (held_.empty()) {
        release();
    }
}

void GyroPointer::feed(const std::vector<gamepad::Event>& events) {
    for (const gamepad::Event& event : events) {
        if (event.kind == gamepad::Event::Kind::Disconnected) {
            std::erase_if(held_, [&event](const auto& held) {
                return held.first == event.source;
            });
        } else if (event.kind == gamepad::Event::Kind::Button && !event.stick &&
                   mice_.contains(event.button)) {
            if (event.pressed) {
                held_.emplace(event.source, event.button);
            } else {
                held_.erase({event.source, event.button});
            }
        }
    }
    if (held_.empty()) {
        restX_ = 0.0;
        restY_ = 0.0;
    }
}

MouseNudge GyroPointer::move(const std::map<std::string, gamepad::Turn>& turns) {
    if (held_.empty()) {
        return {};
    }
    // The fastest button each pad holds.
    std::map<std::string, int> speeds;
    for (const auto& [pad, button] : held_) {
        int& speed = speeds[pad];
        speed = std::max(speed, mice_.at(button).speed);
    }
    for (const auto& [pad, speed] : speeds) {
        const auto turn = turns.find(pad);
        if (turn == turns.end()) {
            continue;
        }
        const auto [x, y] = gyroCounts(turn->second, speed);
        restX_ += x;
        restY_ += y;
    }
    const double dx = std::trunc(restX_);
    const double dy = std::trunc(restY_);
    restX_ -= dx;
    restY_ -= dy;
    return MouseNudge{static_cast<int>(dx), static_cast<int>(dy)};
}

void GyroPointer::release() noexcept {
    held_.clear();
    restX_ = 0.0;
    restY_ = 0.0;
}

} // namespace opensu::input
