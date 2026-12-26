// The screen off and on: picked or after the chosen time untouched, never by itself over a game,
// back on a touch, a pad connecting or the machine waking, that touch kept from the shell until
// the hand lets go.
#include "screen_off.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

#include "support/test_main.hpp"

namespace {

using namespace opensu;
using gamepad::Button;
using gamepad::Event;
using std::chrono::milliseconds;
using std::chrono::minutes;
using std::chrono::seconds;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

struct Screen {
    bool on{false};
    bool refuses{false};
};

class FakeScreens final : public app::ScreenPower {
  public:
    explicit FakeScreens(Screen& screen) : screen_{screen} {
    }
    bool set(bool on) override {
        if (screen_.refuses) {
            return false;
        }
        screen_.on = on;
        return true;
    }

  private:
    Screen& screen_;
};

Event press(Button button, bool down = true) {
    return Event{.kind = Event::Kind::Button, .button = button, .pressed = down, .source = "pad"};
}

struct Rig {
    Screen screen;
    bool lightsOff{false};
    app::ScreenOff off{std::make_unique<FakeScreens>(screen), [this](bool dark) {
                           lightsOff = dark;
                       }};
    app::ScreenOff::Clock::time_point now{std::chrono::hours{1}};
    app::ScreenOff::Pass pass{.pads = {}, .after = minutes{1}};

    /// `later`, a pass with these pad events; whether the shell gets its presses.
    bool after(app::ScreenOff::Clock::duration later, const std::vector<Event>& pads = {}) {
        now += later;
        app::ScreenOff::Pass one = pass;
        one.pads = pads;
        return off.follow(one, now);
    }
};

void untouchedItGoesOff() {
    Rig rig;
    expect(rig.screen.on && !rig.off.off(), "a screen left off is turned on at start");
    expect(rig.after({}) && rig.after(seconds{59}) && rig.screen.on, "on until its time");
    rig.after(seconds{1});
    expect(rig.off.off() && !rig.screen.on && rig.lightsOff && !rig.off.picked(),
           "then the screen and the lights are off");
    expect(!rig.after(seconds{5}, {press(Button::A)}) && rig.screen.on && !rig.lightsOff,
           "a button brings both back and does nothing else");
    expect(!rig.after(milliseconds{16}, {press(Button::Down)}),
           "nor does another before it lets go");
    expect(rig.after(milliseconds{16}, {press(Button::A, false), press(Button::Down, false)}),
           "let go, the pad is the shell's");
    rig.after(seconds{61});
    expect(rig.off.off(), "untouched again, off again");
    rig.pass.after = minutes{0};
    rig.after(seconds{1}, {press(Button::A)});
    rig.after(seconds{1}, {press(Button::A, false)});
    rig.after(minutes{600});
    expect(rig.screen.on, "Never leaves it on");
}

void aHeldWakingTouchEnds() {
    Rig rig;
    rig.after({});
    rig.after(minutes{1});
    rig.pass.touched = true;
    rig.pass.held = true;
    expect(!rig.after(seconds{2}) && rig.screen.on, "a finger brings it back");
    rig.pass.touched = false;
    expect(!rig.after(seconds{2}), "held, it is still the waking touch");
    expect(rig.after(seconds{2}), "but not for ever");
}

void aGameKeepsItOn() {
    Rig rig;
    rig.pass.busy = true;
    rig.after({});
    rig.after(minutes{30});
    expect(rig.screen.on, "a game holds it on");
    rig.pass.busy = false;
    rig.after(minutes{1});
    expect(rig.off.off(), "its end starts the time");
    rig.pass.busy = true;
    rig.after(seconds{1});
    expect(rig.screen.on, "a game that starts is shown");
    expect(rig.off.turnOff(rig.now) && rig.off.picked(), "the player may pick it over a game");
    rig.after(minutes{30});
    expect(!rig.screen.on, "which then plays on in the dark");
}

void theHandThatPickedItLetsGo() {
    Rig rig;
    rig.after({}, {press(Button::A)});
    rig.off.turnOff(rig.now);
    rig.pass.touched = true;
    expect(!rig.after(milliseconds{300}, {press(Button::A, false)}) && !rig.screen.on,
           "a move of the same hand leaves it off");
    rig.pass.touched = false;
    rig.after(minutes{60});
    rig.pass.wakes = 1;
    rig.after(seconds{1});
    expect(rig.screen.on, "the machine waking turns it on");
    rig.off.turnOff(rig.now);
    rig.after(seconds{5}, {Event{.kind = Event::Kind::Connected, .device = "Pad", .source = "b"}});
    expect(rig.screen.on, "and so does a pad that connects");
}

void thePowerButtonLightsTheDark() {
    Rig rig;
    rig.after({});
    expect(!rig.off.takesPowerButton(), "with the screen on the power button is the system's");
    rig.after(minutes{1});
    expect(rig.off.takesPowerButton(), "in the dark it is openSU's");
    rig.pass.touched = true;
    rig.pass.held = true;
    rig.after(seconds{5});
    expect(rig.screen.on && rig.off.takesPowerButton(), "still as its press lights the screen");
    rig.pass.touched = false;
    rig.after(seconds{6});
    expect(rig.off.takesPowerButton(), "and as long as it is held");
    rig.pass.held = false;
    rig.after(milliseconds{16});
    rig.after(milliseconds{900});
    expect(rig.off.takesPowerButton(), "and a moment after, for the system reads it later");
    rig.pass.held = true;
    rig.after(milliseconds{100});
    expect(!rig.off.takesPowerButton(), "another press does not keep it");
    rig.pass.held = false;
    rig.after(minutes{1});
    rig.pass.touched = true;
    rig.after(seconds{5});
    rig.pass.touched = false;
    rig.after(milliseconds{16});
    expect(rig.screen.on && rig.off.takesPowerButton(),
           "a press that came up in the same pass counts too");
    rig.after(seconds{1});
    expect(!rig.off.takesPowerButton(), "then it is the system's");
}

void refusalsAreKept() {
    Rig rig;
    rig.after({});
    rig.screen.refuses = true;
    expect(!rig.off.turnOff(rig.now) && !rig.off.off() && !rig.lightsOff,
           "a screen that cannot be switched is not off");
    rig.screen.refuses = false;
    rig.off.turnOff(rig.now);
    rig.screen.refuses = true;
    rig.after(seconds{2}, {press(Button::A)});
    expect(rig.off.off(), "nor on");
    rig.screen.refuses = false;
    rig.after(seconds{2}, {press(Button::B)});
    expect(rig.screen.on, "the next touch tries again");
    {
        app::ScreenOff none{nullptr, [](bool) {
                            }};
        expect(!none.offered() && !none.turnOff(rig.now) &&
                   none.follow({.pads = {}, .after = minutes{1}}, rig.now) &&
                   none.follow({.pads = {}, .after = minutes{1}}, rig.now + minutes{9}) &&
                   !none.off(),
               "without a screen of its own nothing turns off");
    }
}

} // namespace

int main() try {
    untouchedItGoesOff();
    aHeldWakingTouchEnds();
    aGameKeepsItOn();
    theHandThatPickedItLetsGo();
    thePowerButtonLightsTheDark();
    refusalsAreKept();
    std::printf("screen_off: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
