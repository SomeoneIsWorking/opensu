// The stick mouse: a stick near its centre pushes nothing, a small tilt a little and a full one at
// its speed, every way alike; sticks the mapping leaves alone push nothing.
#include "input/stick_pointer.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu::input;
using opensu::gamepad::PadAxes;
using opensu::gamepad::Stick;
using opensu::test::expect;

constexpr std::int32_t full = opensu::gamepad::virtualStick.max;

std::map<std::string, PadAxes> leftAt(std::int32_t x, std::int32_t y) {
    PadAxes axes;
    axes.sticks.leftX = x;
    axes.sticks.leftY = y;
    return {{"ally", axes}};
}

bool near(double value, double expected) {
    return std::abs(value - expected) < 0.001;
}

void theTiltSetsTheSpeed() {
    const std::map<Stick, StickMouse> left{{Stick::Left, StickMouse{100}}};
    expect(stickPush(left, leftAt(full / 10, -full / 10)) == StickPush{},
           "a stick resting off its centre pushes nothing");
    const StickPush right = stickPush(left, leftAt(full, 0));
    expect(near(right.x, 1.0) && near(right.y, 0.0), "a full tilt pushes at full speed");
    const StickPush half = stickPush(left, leftAt(0, full / 2));
    expect(half.y > 0.1 && half.y < 0.25 && near(half.x, 0.0),
           "half a tilt pushes down at well under half the speed");
    const StickPush corner = stickPush(left, leftAt(-full, -full));
    expect(near(std::hypot(corner.x, corner.y), 1.0) && corner.x < 0.0 && corner.y < 0.0,
           "a corner is no faster than a side");
}

void onlyMappedSticksPush() {
    std::map<std::string, PadAxes> axes = leftAt(full, 0);
    axes["ally"].sticks.rightY = full;
    const StickPush push = stickPush({{Stick::Right, StickMouse{250}}}, axes);
    expect(near(push.x, 0.0) && near(push.y, 2.5), "the right stick alone pushes, at its speed");
    expect(stickPush({}, axes) == StickPush{}, "with no stick mapped nothing does");
}

} // namespace

int main() try {
    theTiltSetsTheSpeed();
    onlyMappedSticksPush();
    std::printf("stick_pointer: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
