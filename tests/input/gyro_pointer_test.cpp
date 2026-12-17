// The gyro mouse: while a pad holds a button its mapping makes the gyro the mouse, that pad's turn
// moves the mouse, yaw across and pitch up and down, at the button's speed, the parts of a count
// kept while held; nothing moves for another pad, a pad without a gyro, or once it is let go.
#include "input/gyro_pointer.hpp"

#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu::input;
using opensu::gamepad::Button;
using opensu::gamepad::Event;
using opensu::gamepad::Turn;
using opensu::test::expect;

Event press(const std::string& pad, Button button, bool pressed = true) {
    Event event;
    event.button = button;
    event.pressed = pressed;
    event.source = pad;
    return event;
}

Event leaves(const std::string& pad) {
    Event event;
    event.kind = Event::Kind::Disconnected;
    event.source = pad;
    return event;
}

/// A turn of `yaw` degrees to the left and `pitch` degrees with the top toward the player.
std::map<std::string, Turn> turned(const std::string& pad, double yaw, double pitch) {
    return {{pad, Turn{{pitch, yaw, 0.0}}}};
}

void theTurnBecomesCounts() {
    const auto [x, y] = gyroCounts(Turn{{2.0, 3.0, 50.0}}, 100);
    expect(x == -3.0 * gyroMouseCountsPerDegree && y == -2.0 * gyroMouseCountsPerDegree,
           "yaw left moves left, the top toward the player moves up, roll moves nothing");
    const auto [fastX, fastY] = gyroCounts(Turn{{-1.0, -1.0, 0.0}}, 250);
    expect(fastX == 2.5 * gyroMouseCountsPerDegree && fastY == 2.5 * gyroMouseCountsPerDegree,
           "the speed scales it, in percent");
}

void onlyWhileHeld() {
    GyroPointer pointer;
    expect(!pointer.bound(), "nothing aims until a mapping says so");
    pointer.bind({{Button::R4, GyroMouse{100}}});
    expect(pointer.bound() && !pointer.aiming(), "M1 aims, once held");
    expect(pointer.move(turned("ally", 10.0, 0.0)) == MouseNudge{},
           "a turn before the press moves nothing");
    pointer.feed({press("ally", Button::R4)});
    expect(pointer.aiming() && pointer.move(turned("ally", -1.0, 0.5)) == MouseNudge{10, -5},
           "while held, a turn right and a tilt toward the player move right and up");
    expect(pointer.move(turned("other", 5.0, 0.0)) == MouseNudge{},
           "another pad's turn moves nothing: it holds no button");
    expect(pointer.move({}) == MouseNudge{}, "a pad without a gyro brings no turn");
    pointer.feed({press("ally", Button::A)});
    expect(pointer.aiming(), "other buttons leave it be");
    pointer.feed({press("ally", Button::R4, false)});
    expect(!pointer.aiming() && pointer.move(turned("ally", 10.0, 0.0)) == MouseNudge{},
           "let go, it stops");
}

void partsOfACountAddUp() {
    GyroPointer pointer;
    pointer.bind({{Button::R4, GyroMouse{100}}});
    pointer.feed({press("ally", Button::R4)});
    int moved = 0;
    for (int i = 0; i < 8; ++i) {
        // A sixteenth of a degree each frame: five eighths of a count.
        moved += pointer.move(turned("ally", -0.0625, 0.0)).dx;
    }
    expect(moved == 5, "parts of a count add up over the frames rather than being lost");
    pointer.feed({press("ally", Button::R4, false), press("ally", Button::R4)});
    expect(pointer.move(turned("ally", -0.0625, 0.0)) == MouseNudge{},
           "a new hold starts from no part of a count");
}

void theFastestHeldButtonCounts() {
    GyroPointer pointer;
    pointer.bind({{Button::R4, GyroMouse{100}}, {Button::L4, GyroMouse{300}}});
    pointer.feed({press("ally", Button::R4), press("ally", Button::L4)});
    expect(pointer.move(turned("ally", -1.0, 0.0)) == MouseNudge{30, 0},
           "a pad holding two aiming buttons moves at the faster");
    pointer.feed({press("pad", Button::R4)});
    expect(pointer.move({{"ally", Turn{{0.0, -1.0, 0.0}}}, {"pad", Turn{{0.0, -1.0, 0.0}}}}) ==
               MouseNudge{40, 0},
           "two pads aiming at once both move it");
    pointer.feed({leaves("ally")});
    expect(pointer.move(turned("ally", -1.0, 0.0)) == MouseNudge{},
           "a pad that left holds nothing");
}

void bindingAgainLetsGo() {
    GyroPointer pointer;
    pointer.bind({{Button::R4, GyroMouse{100}}});
    pointer.feed({press("ally", Button::R4)});
    pointer.bind({{Button::L4, GyroMouse{100}}});
    expect(!pointer.aiming(), "a button that no longer aims is let go");
    pointer.feed({press("ally", Button::L4)});
    pointer.release();
    expect(!pointer.aiming() && pointer.move(turned("ally", -1.0, 0.0)) == MouseNudge{},
           "released, as when a menu takes the controls, nothing moves");
    pointer.bind({});
    pointer.feed({press("ally", Button::L4)});
    expect(!pointer.bound() && !pointer.aiming(), "with no aiming button nothing is held");
}

} // namespace

int main() try {
    theTurnBecomesCounts();
    onlyWhileHeld();
    partsOfACountAddUp();
    theFastestHeldButtonCounts();
    bindingAgainLetsGo();
    std::printf("gyro_pointer: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
