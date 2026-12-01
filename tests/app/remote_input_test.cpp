// The keys remote play sends: a shortcut this Painted Wall acted on, and a key held when a menu
// took the controls, stay here until let go, so the Shift-Tab that opens or closes the Guide never
// reaches the host. A pointer held for a game that hides its cursor sends motion, not its place.
#include "remote_input.hpp"

#include <cstdint>
#include <cstdio>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using paintedwall::app::PointerFrame;
using paintedwall::app::RemoteInput;
using paintedwall::test::expect;

constexpr std::uint8_t shift = 225;
constexpr std::uint8_t tab = 43;
constexpr std::uint8_t letterA = 4;

std::vector<std::uint8_t> sent(RemoteInput& input, const std::vector<std::uint8_t>& held) {
    input.keys(held);
    return input.take().keys.held;
}

} // namespace

int main() try {
    RemoteInput input;
    expect(sent(input, {shift}) == std::vector{shift}, "a key pressed in play goes to the host");

    // Shift-Tab opens this Painted Wall's Guide, in a frame the host's game still has the controls.
    input.keepKeys();
    expect(sent(input, {shift, tab}).empty(), "the shortcut that opened the Guide stays here");
    // The menu has the controls.
    input.release();
    expect(input.take().keys.held.empty(), "a menu's frame sends no keys");
    // Shift-Tab again closes it, and the controls come back with both still held.
    expect(sent(input, {shift, tab}).empty(), "the keys that closed the menu stay here");
    expect(sent(input, {shift, tab, letterA}) == std::vector{letterA},
           "a key pressed after the menu goes to the host");
    expect(sent(input, {letterA}) == std::vector{letterA},
           "letting the kept keys go sends nothing");
    expect(sent(input, {letterA, tab}) == (std::vector{letterA, tab}),
           "a kept key pressed again goes to the host");

    const paintedwall::display::Placed picture{.x = 0, .y = 0, .width = 101, .height = 101};
    PointerFrame at;
    at.point = paintedwall::ui::Point{50.0F, 25.0F};
    input.pointer(at, picture, false);
    const paintedwall::stream::wire::MouseState placed = input.take().mouse;
    expect(placed.x == 32768 && placed.y == 16384,
           "a free pointer sends its place over the picture");
    PointerFrame moved;
    moved.point = paintedwall::ui::Point{90.0F, 90.0F};
    moved.counts = paintedwall::ui::Point{2.5F, -1.5F};
    input.pointer(moved, picture, true);
    input.pointer(moved, picture, true);
    const paintedwall::stream::wire::MouseState held = input.take().mouse;
    expect(held.moveX == placed.moveX + 5 && held.moveY == placed.moveY - 3,
           "a held pointer sends its motion in whole counts");
    expect(held.x == placed.x && held.y == placed.y, "a held pointer keeps the place it had");
    std::printf("remote_input: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
