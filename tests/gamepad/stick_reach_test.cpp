// How far a stick has reached in each direction, and its weakest once it has been round.
#include "stick_reach.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <numbers>
#include <optional>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::gamepad::gateDirections;
using opensu::gamepad::StickReach;
using opensu::test::expect;

/// The stick at `radius` (1 being the circle) towards `degrees`, turning down.
void push(StickReach& reach, float degrees, float radius) {
    const float angle = degrees * std::numbers::pi_v<float> / 180.0f;
    reach.add(static_cast<std::int32_t>(std::lround(std::cos(angle) * radius * 32767.0f)),
              static_cast<std::int32_t>(std::lround(std::sin(angle) * radius * 32767.0f)));
}

} // namespace

int main() try {
    StickReach reach;
    push(reach, 0.0f, 0.3f);
    expect(reach.reach()[0] == 0.0f, "a reading near the middle says nothing about the edge");
    push(reach, 0.0f, 0.9f);
    push(reach, 0.0f, 0.8f);
    expect(std::abs(reach.reach()[0] - 0.9f) < 0.01f, "a direction keeps its farthest reach");
    push(reach, 90.0f, 0.95f);
    expect(reach.reach()[gateDirections / 4] > 0.9f, "down is a quarter of the way round");
    expect(!reach.weakest(), "no weakest before the stick has been round");

    for (int step = 0; step < 64; ++step) {
        const float degrees = static_cast<float>(step) * 360.0f / 64.0f;
        push(reach, degrees, degrees > 215.0f && degrees < 235.0f ? 0.86f : 1.0f);
    }
    const std::optional<StickReach::Weakest> weakest = reach.weakest();
    expect(weakest.has_value(), "the weakest is named once the stick has been round");
    if (weakest) {
        expect(std::abs(weakest->reach - 0.86f) < 0.01f, "it is the shortest reach");
        expect(weakest->degrees > 210.0f && weakest->degrees < 240.0f, "towards up-left");
    }

    reach.clear();
    expect(!reach.weakest() && reach.reach()[0] == 0.0f, "clearing forgets every direction");
    std::printf("stick_reach: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
