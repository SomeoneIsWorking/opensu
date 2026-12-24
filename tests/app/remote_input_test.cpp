// The keys remote play sends: a shortcut this openSU acted on, and a key held when a menu
// took the controls, stay here until let go, so the Shift-Tab that opens or closes the Guide never
// reaches the host. A pointer held for a game that hides its cursor sends motion, not its place.
#include "remote_input.hpp"
#include "remote_mouse.hpp"

#include <cstdint>
#include <cstdio>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::app::PointerFrame;
using opensu::app::RemoteInput;
using opensu::test::expect;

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

    // Shift-Tab opens this openSU's Guide, in a frame the host's game still has the controls.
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

    using opensu::gamepad::Button;
    using opensu::gamepad::Event;
    const auto bit = [](Button button) {
        return 1U << static_cast<unsigned>(button);
    };
    const std::vector<opensu::gamepad::Chord> kept{{Button::Guide, Button::Y}};
    input.chords({Event{.button = Button::Guide, .pressed = true}}, kept);
    expect(input.take().pad.buttons == bit(Button::Guide), "Guide is held for the host's chords");
    input.chords({Event{.button = Button::B, .pressed = true}}, kept);
    expect(input.take().pad.buttons == bit(Button::Guide), "this openSU's own chord stays here");
    input.chords({Event{.button = Button::Y, .pressed = true}}, kept);
    expect(input.take().pad.buttons == (bit(Button::Guide) | bit(Button::Y)),
           "the chord that gives the game Guide goes to the host");
    input.chords({Event{.button = Button::Y}, Event{.button = Button::Guide}}, kept);
    expect(input.take().pad.buttons == 0, "and is let go with its buttons");
    input.chords({Event{.button = Button::Guide, .pressed = true},
                  Event{.button = Button::Y, .pressed = true}, Event{.button = Button::Y},
                  Event{.button = Button::Guide}},
                 kept);
    expect(input.take().pad.buttons == (bit(Button::Guide) | bit(Button::Y)),
           "a chord within one frame is sent for that frame");
    expect(input.take().pad.buttons == 0, "and only for it");
    input.chords({Event{.button = Button::QuickMenu, .pressed = true}}, kept);
    input.release();
    expect(input.take().pad.buttons == 0, "a menu that takes the controls ends a chord");

    const opensu::display::Placed picture{.x = 0, .y = 0, .width = 101, .height = 101};
    PointerFrame at;
    at.point = opensu::ui::Point{50.0F, 25.0F};
    input.pointer(at, picture, false);
    const opensu::stream::wire::MouseState placed = input.take().mouse;
    expect(placed.x == 32768 && placed.y == 16384,
           "a free pointer sends its place over the picture");
    PointerFrame moved;
    moved.point = opensu::ui::Point{90.0F, 90.0F};
    moved.counts = opensu::ui::Point{2.5F, -1.5F};
    input.pointer(moved, picture, true);
    input.pointer(moved, picture, true);
    const opensu::stream::wire::MouseState held = input.take().mouse;
    expect(held.moveX == placed.moveX + 5 && held.moveY == placed.moveY - 3,
           "a held pointer sends its motion in whole counts");
    expect(held.x == placed.x && held.y == placed.y, "a held pointer keeps the place it had");

    // The pads' own mouse goes with the rest, and a menu lets go of its buttons.
    opensu::app::RemoteMouse mouse{input, [] {
                                       return true;
                                   }};
    mouse.nudge(4, -2);
    mouse.press(opensu::input::MouseButton::Right, true);
    const opensu::stream::wire::MouseState nudged = input.take().mouse;
    expect(nudged.moveX == held.moveX + 4 && nudged.moveY == held.moveY - 2 && nudged.buttons == 4,
           "the pads' mouse moves and clicks in the host's game");
    input.pointer(at, picture, false);
    mouse.point(1.0, 0.0);
    input.pointer(at, picture, false);
    const opensu::stream::wire::MouseState pointed = input.take().mouse;
    expect(pointed.x == 65535 && pointed.y == 0, "a still pointer leaves the pads' place alone");
    mouse.press(opensu::input::MouseButton::Right, false);
    mouse.press(opensu::input::MouseButton::Middle, true);
    expect(input.take().mouse.buttons == 2, "each button is let go on its own");
    input.release();
    expect(input.take().mouse.buttons == 0, "a menu lets go of the pads' click");

    // The pad whose axes stand for the player's sends its motion, and stops turning when it goes.
    const std::map<std::string, opensu::gamepad::PadAxes> pads{{"/dev/input/event3", {}},
                                                               {"/dev/input/event7", {}}};
    const opensu::gamepad::Motion turning{
        .gyro = {2048, 0, -10}, .accel = {0, 8192, 0}, .timestampUs = 1234};
    std::map<std::string, opensu::gamepad::Motion> motions{{"/dev/input/event7", turning}};
    expect(!RemoteInput::moves(pads, motions), "another pad's motion is not the player's");
    input.axes(pads);
    input.motions(motions);
    expect(!input.take().motion, "nor is it sent");
    motions["/dev/input/event3"] = turning;
    expect(RemoteInput::moves(pads, motions), "the player's pad has motion sensors");
    input.motions(motions);
    const std::optional<opensu::stream::wire::PadMotion> sentMotion = input.take().motion;
    expect(sentMotion && sentMotion->gyro == turning.gyro && sentMotion->accel == turning.accel &&
               sentMotion->timestampUs == 1234,
           "its motion is sent");
    input.release();
    const std::optional<opensu::stream::wire::PadMotion> released = input.take().motion;
    expect(released && released->gyro == decltype(released->gyro){} &&
               released->accel == turning.accel,
           "a menu's frame stops the turn and keeps the pad's tilt");
    input.axes(pads);
    input.motions({});
    const std::optional<opensu::stream::wire::PadMotion> gone = input.take().motion;
    expect(gone && gone->gyro == decltype(gone->gyro){} && gone->accel == turning.accel,
           "a pad whose sensors went stops turning too");

    std::printf("remote_input: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
