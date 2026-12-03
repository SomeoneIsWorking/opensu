// The fixed mapping from pads and keys to RETRO_DEVICE_JOYPAD.
#include "joypad.hpp"

#include <cstdio>
#include <string>

#include <SDL3/SDL_scancode.h>
#include <libretro.h>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using paintedwall::gamepad::Button;
using paintedwall::gamepad::Event;
using paintedwall::retro::Joypad;
using paintedwall::test::expect;

Event press(Button button, bool pressed, const std::string& source) {
    Event event;
    event.kind = Event::Kind::Button;
    event.button = button;
    event.pressed = pressed;
    event.source = source;
    return event;
}

void mapping() {
    expect(Joypad::idOf(Button::A) == RETRO_DEVICE_ID_JOYPAD_B, "the bottom face button is B");
    expect(Joypad::idOf(Button::B) == RETRO_DEVICE_ID_JOYPAD_A, "the right face button is A");
    expect(Joypad::idOf(Button::X) == RETRO_DEVICE_ID_JOYPAD_Y, "the left face button is Y");
    expect(Joypad::idOf(Button::Y) == RETRO_DEVICE_ID_JOYPAD_X, "the top face button is X");
    expect(Joypad::idOf(Button::L1) == RETRO_DEVICE_ID_JOYPAD_L, "L1 is L");
    expect(Joypad::idOf(Button::R2) == RETRO_DEVICE_ID_JOYPAD_R2, "R2 is R2");
    expect(Joypad::idOf(Button::Select) == RETRO_DEVICE_ID_JOYPAD_SELECT, "Select is Select");
    expect(Joypad::idOf(Button::Up) == RETRO_DEVICE_ID_JOYPAD_UP, "Up is Up");
    expect(!Joypad::idOf(Button::Guide), "Guide belongs to the shell");
    expect(Joypad::buttonOf(RETRO_DEVICE_ID_JOYPAD_B) == Button::A, "libretro's B is bottom");
    expect(Joypad::buttonOf(RETRO_DEVICE_ID_JOYPAD_L2) == Button::L2, "L2 is L2");
    expect(!Joypad::buttonOf(99), "an id past the pad is no control");
    expect(Joypad::idOfKey(SDL_SCANCODE_Z) == RETRO_DEVICE_ID_JOYPAD_B, "Z is B");
    expect(Joypad::idOfKey(SDL_SCANCODE_X) == RETRO_DEVICE_ID_JOYPAD_A, "X is A");
    expect(Joypad::idOfKey(SDL_SCANCODE_A) == RETRO_DEVICE_ID_JOYPAD_Y, "A is Y");
    expect(Joypad::idOfKey(SDL_SCANCODE_S) == RETRO_DEVICE_ID_JOYPAD_X, "S is X");
    expect(Joypad::idOfKey(SDL_SCANCODE_Q) == RETRO_DEVICE_ID_JOYPAD_L, "Q is L");
    expect(Joypad::idOfKey(SDL_SCANCODE_W) == RETRO_DEVICE_ID_JOYPAD_R, "W is R");
    expect(Joypad::idOfKey(SDL_SCANCODE_RETURN) == RETRO_DEVICE_ID_JOYPAD_START, "Enter is Start");
    expect(Joypad::idOfKey(SDL_SCANCODE_RSHIFT) == RETRO_DEVICE_ID_JOYPAD_SELECT,
           "Right Shift is Select");
    expect(Joypad::idOfKey(SDL_SCANCODE_LEFT) == RETRO_DEVICE_ID_JOYPAD_LEFT, "Left is Left");
    expect(!Joypad::idOfKey(SDL_SCANCODE_ESCAPE), "Escape drives no button");
}

void state() {
    Joypad joypad;
    joypad.apply(press(Button::A, true, "/dev/input/event3"));
    expect(joypad.state(0, RETRO_DEVICE_ID_JOYPAD_B) == 1, "a held button reads 1");
    expect(joypad.state(0, RETRO_DEVICE_ID_JOYPAD_A) == 0, "another button reads 0");
    joypad.key(SDL_SCANCODE_RETURN, true);
    expect(joypad.state(0, RETRO_DEVICE_ID_JOYPAD_MASK) ==
               static_cast<std::int16_t>((1U << RETRO_DEVICE_ID_JOYPAD_B) |
                                         (1U << RETRO_DEVICE_ID_JOYPAD_START)),
           "the mask holds pad and keyboard buttons");
    joypad.key(SDL_SCANCODE_RETURN, false);
    joypad.apply(press(Button::A, false, "/dev/input/event3"));
    expect(joypad.state(0, RETRO_DEVICE_ID_JOYPAD_MASK) == 0, "released buttons read 0");
}

void twoSources() {
    Joypad joypad;
    // The hat and the stick report Up separately; the button is up only when both let go.
    joypad.apply(press(Button::Up, true, "pad"));
    joypad.apply(press(Button::Up, true, "pad"));
    joypad.apply(press(Button::Up, false, "pad"));
    expect(joypad.state(0, RETRO_DEVICE_ID_JOYPAD_UP) == 1, "Up stays held by its other source");
    joypad.apply(press(Button::Up, false, "pad"));
    expect(joypad.state(0, RETRO_DEVICE_ID_JOYPAD_UP) == 0, "Up is released by both");
    joypad.apply(press(Button::Start, true, "one"));
    joypad.apply(press(Button::Start, true, "two"));
    joypad.apply(press(Button::Start, false, "one"));
    expect(joypad.state(0, RETRO_DEVICE_ID_JOYPAD_START) == 1, "a second pad keeps Start held");
    Event gone;
    gone.kind = Event::Kind::Disconnected;
    gone.source = "two";
    joypad.apply(gone);
    expect(joypad.state(0, RETRO_DEVICE_ID_JOYPAD_START) == 0, "a pad leaving lets its buttons go");
    joypad.apply(press(Button::Guide, true, "one"));
    expect(joypad.state(0, RETRO_DEVICE_ID_JOYPAD_MASK) == 0, "Guide reaches no core button");
}

void sticks() {
    Joypad joypad;
    joypad.sticks("one", {.leftX = 1000, .leftY = -20000, .rightX = 0, .rightY = 0});
    joypad.sticks("two", {.leftX = -3000, .leftY = 0, .rightX = 0, .rightY = 32767});
    expect(joypad.analog(0, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) == -3000,
           "of two pads the stick further out wins");
    expect(joypad.analog(0, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y) == -20000,
           "the left stick's y");
    expect(joypad.analog(0, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y) == 32767,
           "the right stick's y");
    expect(joypad.analog(0, RETRO_DEVICE_INDEX_ANALOG_BUTTON, RETRO_DEVICE_ID_JOYPAD_R2) == 0,
           "analogue buttons read 0");
    Event gone;
    gone.kind = Event::Kind::Disconnected;
    gone.source = "two";
    joypad.apply(gone);
    expect(joypad.analog(0, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y) == 0,
           "a pad leaving centres its sticks");
}

void players() {
    Joypad joypad{2};
    joypad.sticks("one", {});
    expect(!joypad.portOf("one"), "a pad that has done nothing plays on no port yet");
    joypad.sticks("drifting", {.leftX = 2500, .leftY = -1800, .rightX = 0, .rightY = 900});
    expect(!joypad.portOf("drifting"), "a stick drifting near rest takes no port");
    joypad.apply(press(Button::Start, true, "two"));
    joypad.apply(press(Button::A, true, "one"));
    expect(joypad.portOf("two") == 0U && joypad.portOf("one") == 1U,
           "each pad takes the lowest free port when first heard from");
    expect(joypad.state(0, RETRO_DEVICE_ID_JOYPAD_MASK) == (1 << RETRO_DEVICE_ID_JOYPAD_START) &&
               joypad.state(1, RETRO_DEVICE_ID_JOYPAD_MASK) == (1 << RETRO_DEVICE_ID_JOYPAD_B),
           "and each port reads only its own pad");
    joypad.key(SDL_SCANCODE_X, true);
    expect(joypad.state(0, RETRO_DEVICE_ID_JOYPAD_A) == 1 &&
               joypad.state(1, RETRO_DEVICE_ID_JOYPAD_A) == 0,
           "the keyboard is port 0");
    joypad.apply(press(Button::Up, true, "three"));
    expect(!joypad.portOf("three") && joypad.state(0, RETRO_DEVICE_ID_JOYPAD_UP) == 0 &&
               joypad.state(1, RETRO_DEVICE_ID_JOYPAD_UP) == 0,
           "a pad beyond the players plays on none");
    joypad.hold("one", {});
    expect(joypad.portOf("one") == 1U && joypad.state(1, RETRO_DEVICE_ID_JOYPAD_MASK) == 0,
           "a pad letting go keeps its port");
    joypad.sticks("one", {.leftX = 4000, .leftY = 0, .rightX = 0, .rightY = 0});
    expect(joypad.analog(1, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) == 4000 &&
               joypad.analog(0, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) == 0,
           "sticks are per port too");
    Event gone;
    gone.kind = Event::Kind::Disconnected;
    gone.source = "two";
    joypad.apply(gone);
    joypad.apply(press(Button::Up, true, "three"));
    expect(joypad.portOf("three") == 0U && joypad.portOf("one") == 1U,
           "a pad leaving frees its port for the next, and the others keep theirs");
}

} // namespace

int main() try {
    mapping();
    state();
    twoSources();
    sticks();
    players();
    std::printf("joypad: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
