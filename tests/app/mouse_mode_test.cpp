// Mouse mode: the preset over a game's mapping as chosen by hand, a mapping's own mouse kept or
// taken out, and the choice gone when the game starts anew.
#include "mouse_mode.hpp"

#include <cstdio>
#include <map>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using app::MouseMode;
using gamepad::Button;
using gamepad::Stick;
using input::MouseButton;
using test::expect;

void theChoiceIsTheGames() {
    const std::map<Button, MouseButton> presetClicks{{Button::L1, MouseButton::Right},
                                                     {Button::R1, MouseButton::Left}};
    MouseMode mode;
    input::ButtonMap map;
    expect(map.setButton(Button::A, input::PadOutput{Button::B}).empty(), "a mapping of its own");
    expect(!mode.on("game", map) && mode.applied("game", map) == map,
           "with nothing chosen a game plays with its mapping");
    mode.choose("game", true);
    const input::ButtonMap played = mode.applied("game", map);
    expect(mode.on("game", map) && played.stickMice().contains(Stick::Left) &&
               played.clicks() == presetClicks &&
               played.output(Button::A) == input::ButtonOutput{input::PadOutput{Button::B}},
           "on, the left stick, R1 and L1 are the mouse over the rest of its mapping");
    expect(!mode.on("other", map), "for that game alone");
    mode.forget("game");
    expect(!mode.on("game", map), "and until it starts anew");
}

void aSetupWindowTurnsItOn() {
    MouseMode mode;
    const input::ButtonMap map{};
    expect(mode.showSetup("game") && !mode.showSetup("game"), "a setup window shows once");
    expect(mode.on("game", map) && !mode.on("other", map), "its game is in mouse mode");
    mode.choose("game", false);
    expect(!mode.on("game", map), "unless the player turned it off");
    mode.forget("game");
    expect(mode.showSetup({}) && !mode.on("game", map), "and it ends with the window");
}

void aMappingsOwnMouse() {
    MouseMode mode;
    input::ButtonMap map;
    expect(map.setStick(Stick::Right, input::StickMouse{200}).empty(), "the right stick's mouse");
    expect(mode.on("game", map), "a mapping with a stick mouse is in mouse mode");
    mode.choose("game", true);
    expect(mode.applied("game", map) == map, "and keeps its own mouse when it is turned on");
    mode.choose("game", false);
    expect(!mode.on("game", map) && mode.applied("game", map).stickMice().empty(),
           "off by hand, the stick is itself");
}

/// What shows the mouse mode hears each change of it, and nothing when it stays.
void whatShowsItHears() {
    MouseMode mode;
    int told = 0;
    const observe::Subscription watch = mode.observed().subscribe([&told](const MouseMode::State&) {
        ++told;
    });
    mode.choose("game", true);
    mode.choose("game", true);
    expect(told == 1, "a choice is told once");
    mode.showSetup("game");
    mode.showSetup("game");
    expect(told == 2, "so is a setup window");
    mode.forget("game");
    mode.forget("game");
    expect(told == 3, "and the choice gone");
}

} // namespace

int main() try {
    theChoiceIsTheGames();
    aSetupWindowTurnsItOn();
    aMappingsOwnMouse();
    whatShowsItHears();
    std::printf("mouse_mode: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
