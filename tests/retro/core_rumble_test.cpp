// What a core asks of a port's motors reaches the pad last played there, once per change.
#include "core_rumble.hpp"

#include <cstdio>
#include <string>
#include <vector>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::gamepad::Button;
using opensu::gamepad::Event;
using opensu::gamepad::Rumble;
using opensu::retro::CoreRumble;
using opensu::retro::Joypad;
using opensu::test::expect;

struct Played {
    std::string source;
    Rumble rumble;
    bool operator==(const Played&) const = default;
};

struct Pads {
    Joypad joypad;
    CoreRumble rumble;

    explicit Pads(unsigned players) : joypad{players} {
    }
    void press(const std::string& source) {
        Event event;
        event.kind = Event::Kind::Button;
        event.button = Button::A;
        event.pressed = true;
        event.source = source;
        joypad.apply(event);
    }
    void leave(const std::string& source) {
        Event event;
        event.kind = Event::Kind::Disconnected;
        event.source = source;
        joypad.apply(event);
    }
    std::vector<Played> service(bool resting = false) {
        std::vector<Played> played;
        rumble.service(joypad, resting, [&played](const std::string& source, const Rumble& asked) {
            played.push_back({source, asked});
        });
        return played;
    }
};

using Changes = std::vector<Played>;

void onePlayer() {
    Pads pads{1};
    expect(pads.rumble.ask(0, RETRO_RUMBLE_STRONG, 0x8000), "a port's motor is taken");
    expect(!pads.rumble.ask(64, RETRO_RUMBLE_STRONG, 1), "a port there is not is refused");
    expect(pads.service().empty(), "nothing plays before a pad is played");
    pads.press("a");
    expect(pads.service() == Changes{{"a", {.strong = 0x8000}}}, "the pad played rumbles");
    expect(pads.service().empty(), "what has not changed is not told again");
    pads.rumble.ask(0, RETRO_RUMBLE_WEAK, 0x4000);
    expect(pads.service() == Changes{{"a", {.strong = 0x8000, .weak = 0x4000}}},
           "both motors go together");
    pads.press("b");
    expect(pads.service() == Changes{{"a", {}}, {"b", {.strong = 0x8000, .weak = 0x4000}}},
           "the rumble moves to the pad played now");
    expect(pads.service(true) == Changes{{"b", {}}}, "a game held under the Guide is still");
    expect(pads.service() == Changes{{"b", {.strong = 0x8000, .weak = 0x4000}}},
           "and goes on with it");
    pads.rumble.ask(0, RETRO_RUMBLE_STRONG, 0);
    pads.rumble.ask(0, RETRO_RUMBLE_WEAK, 0);
    expect(pads.service() == Changes{{"b", {}}}, "the core stops it");
}

void ports() {
    Pads pads{2};
    pads.press("a");
    pads.press("b");
    pads.rumble.ask(1, RETRO_RUMBLE_STRONG, 7);
    expect(pads.service() == Changes{{"b", {.strong = 7}}}, "port 2 is the second pad's alone");
    pads.leave("b");
    expect(pads.service() == Changes{{"b", {}}}, "a pad that left plays nothing");
}

void netplay() {
    Pads pads{1};
    pads.rumble.playedHere(1);
    pads.press("a");
    pads.rumble.ask(0, RETRO_RUMBLE_STRONG, 7);
    expect(pads.service().empty(), "the other player's rumble stays there");
    pads.rumble.ask(1, RETRO_RUMBLE_STRONG, 9);
    expect(pads.service() == Changes{{"a", {.strong = 9}}}, "this player's comes here");
}

} // namespace

int main() try {
    onePlayer();
    ports();
    netplay();
    std::printf("core_rumble: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
