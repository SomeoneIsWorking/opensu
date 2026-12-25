// A touch that goes down in the left edge's band is the shell's until it lifts; any other, and the
// mouse, are left to whoever has the controls.
#include <cstdio>
#include <utility>
#include <vector>

#include "edge_touch.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::app::EdgeTouch;
using opensu::app::PointerFrame;
using opensu::test::expect;

constexpr float band = 40.0F;

PointerFrame finger(float x, std::vector<bool> primary) {
    PointerFrame frame;
    frame.point = opensu::ui::Point{x, 500.0F};
    frame.primary = std::move(primary);
    frame.touch = true;
    return frame;
}

void aSwipeFromTheEdgeIsTheShells() {
    EdgeTouch edge;
    expect(edge.shells(finger(2.0F, {true}), band), "a finger down in the band is the shell's");
    PointerFrame held = finger(10.0F, {});
    held.touch = false;
    expect(!edge.shells(held, band), "the window holding the pointer between its events is not");
    expect(edge.shells(finger(200.0F, {}), band), "and stays so as it slides out of the band");
    expect(edge.shells(finger(200.0F, {false}), band), "up to the frame it lifts in");
    expect(!edge.shells(finger(200.0F, {}), band), "then nothing is held");
}

void aTapInTheBandIsTheShells() {
    EdgeTouch edge;
    expect(edge.shells(finger(30.0F, {true, false}), band),
           "a tap within one frame is the shell's");
    expect(!edge.shells(finger(30.0F, {}), band), "and is over");
}

void otherTouchesAndTheMouseAreNot() {
    EdgeTouch edge;
    expect(!edge.shells(finger(300.0F, {true}), band), "a finger down elsewhere is the game's");
    expect(!edge.shells(finger(10.0F, {}), band), "even when it slides into the band");
    PointerFrame mouse = finger(5.0F, {true});
    mouse.touch = false;
    expect(!edge.shells(mouse, band), "the mouse at the edge is the game's");
}

void aTouchOnTheKeyboardIsTheShells() {
    EdgeTouch edge;
    const opensu::touch::Box keyboard{.x = 100.0F, .y = 400.0F, .width = 500.0F, .height = 200.0F};
    expect(edge.shells(finger(300.0F, {true}), band, keyboard) &&
               edge.shells(finger(900.0F, {false}), band, keyboard),
           "a finger that went down on the keyboard is the shell's until it lifts");
    expect(!edge.shells(finger(700.0F, {true}), band, keyboard), "one beside it is the game's");
}

} // namespace

int main() try {
    aSwipeFromTheEdgeIsTheShells();
    aTapInTheBandIsTheShells();
    otherTouchesAndTheMouseAreNot();
    aTouchOnTheKeyboardIsTheShells();
    std::printf("edge_touch: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
