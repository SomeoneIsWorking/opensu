// The pads as a game's mouse: a stick points across a picture whose game shows its cursor and moves
// one that hides it, buttons click, a chord's buttons do not, and everything is let go with the
// controls.
#include "pad_mouse.hpp"

#include <chrono>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "input/shortcuts.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace std::chrono_literals;
using namespace opensu;
using app::PadMouse;
using gamepad::Button;
using gamepad::Stick;
using input::MouseButton;
using test::expect;

constexpr gpu2d::PixelSize picture{.width = 1000, .height = 500};

/// What the game was sent.
struct Sent {
    bool hidden{false};
    bool ready{true};
    input::MouseNudge moved;
    std::vector<std::pair<double, double>> points;
    std::vector<std::pair<MouseButton, bool>> clicks;
    std::vector<int> turns;
};

class RecordedMouse final : public app::GameMouse {
  public:
    explicit RecordedMouse(Sent& sent) : sent_{sent} {
    }
    void nudge(int dx, int dy) override {
        sent_.moved.dx += dx;
        sent_.moved.dy += dy;
    }
    void point(double x, double y) override {
        sent_.points.emplace_back(x, y);
    }
    void press(MouseButton button, bool down) override {
        sent_.clicks.emplace_back(button, down);
    }
    void turn(int notches) override {
        sent_.turns.push_back(notches);
    }
    bool ready() override {
        return sent_.ready;
    }
    bool hidesCursor() override {
        return sent_.hidden;
    }

  private:
    Sent& sent_;
};

struct Rig {
    Rig() {
        input::ButtonMap map;
        expect(map.setStick(Stick::Left, input::StickMouse{}).empty() &&
                   map.setButton(Button::R1, MouseButton::Left).empty() &&
                   map.setButton(Button::L1, MouseButton::Right).empty(),
               "a stick and two buttons are the mouse");
        mouse.play(map);
        frame();
    }
    /// One 50 ms frame with the left stick at `x`, `y` of its travel.
    void frame(double x = 0.0, double y = 0.0, bool controls = true) {
        now += 50ms;
        PadMouse::Pads pads;
        pads.axes["pad"].sticks.leftX = static_cast<int>(x * gamepad::virtualStick.max);
        pads.axes["pad"].sticks.leftY = static_cast<int>(y * gamepad::virtualStick.max);
        mouse.follow(controls, pads, picture, now);
    }
    void button(Button button, bool pressed) {
        gamepad::Event event;
        event.button = button;
        event.pressed = pressed;
        event.source = "pad";
        mouse.feed({event}, now);
    }

    Sent sent;
    input::Shortcuts shortcuts;
    input::ChordSet chords{shortcuts};
    PadMouse mouse{chords, [this] {
                       return std::make_unique<RecordedMouse>(sent);
                   }};
    PadMouse::Clock::time_point now{};
};

void aShownCursorIsPointed() {
    Rig rig;
    expect(!rig.mouse.pointer(), "no arrow until a stick moves");
    for (int i = 0; i < 4; ++i) {
        rig.frame(1.0, 0.0);
    }
    expect(rig.sent.moved == input::MouseNudge{} && rig.sent.points.size() == 4,
           "a stick points while the cursor shows");
    const double across = 0.5 + 0.2 * PadMouse::heightsPerSecond * 500.0 / 1000.0;
    const auto [x, y] = rig.sent.points.back();
    expect(x > across - 0.01 && x < across + 0.01 && y == 0.5,
           "at the same speed across as down the picture");
    expect(rig.mouse.pointer().has_value(), "and the arrow shows");
    rig.mouse.yield(0.1, 0.2);
    expect(!rig.mouse.pointer(), "the real mouse takes the arrow away");
    rig.frame(0.0, 1.0);
    expect(rig.sent.points.back().first == 0.1 && rig.sent.points.back().second > 0.2,
           "and the stick goes on from where it left it");
    for (int i = 0; i < 100; ++i) {
        rig.frame(0.0, 1.0);
    }
    expect(rig.sent.points.back().second == 1.0, "no further than the picture's edge");
}

void aHiddenCursorIsMoved() {
    Rig rig;
    rig.sent.hidden = true;
    for (int i = 0; i < 10; ++i) {
        rig.frame(-1.0, 0.0);
    }
    const int half = static_cast<int>(PadMouse::countsPerSecond / 2);
    expect(rig.sent.points.empty() && rig.sent.moved.dx <= -half + 1 &&
               rig.sent.moved.dx >= -half - 1 && rig.sent.moved.dy == 0,
           "half a second of a full tilt is half a second's counts");
    expect(!rig.mouse.pointer(), "with no arrow over the game's own");
}

void buttonsClick() {
    Rig rig;
    rig.button(Button::R1, true);
    rig.button(Button::R1, false);
    rig.frame();
    expect(rig.sent.clicks == std::vector<std::pair<MouseButton, bool>>{{MouseButton::Left, true}},
           "a tap within a frame is seen going down");
    rig.frame();
    expect(rig.sent.clicks.back() == std::pair{MouseButton::Left, false}, "and up on the next");
    rig.sent.ready = false;
    rig.button(Button::L1, true);
    rig.frame();
    expect(rig.sent.clicks.size() == 2, "a click waits until the mouse is there");
    rig.sent.ready = true;
    rig.frame();
    expect(rig.sent.clicks.back() == std::pair{MouseButton::Right, true}, "L1 right-clicks");
    rig.frame(0.0, 0.0, false);
    expect(rig.sent.clicks.back() == std::pair{MouseButton::Right, false},
           "a menu over the game lets go of it");
    const std::size_t before = rig.sent.clicks.size();
    rig.button(Button::L1, false);
    rig.button(Button::R1, true);
    rig.frame();
    expect(rig.sent.clicks.size() == before, "a press in the menu clicks nothing in the game");
}

void aPressTurnsTheWheelOneNotch() {
    Rig rig;
    input::ButtonMap map;
    expect(map.setButton(Button::Up, MouseButton::WheelUp).empty() &&
               map.setButton(Button::Down, MouseButton::WheelDown).empty(),
           "two buttons are the wheel");
    rig.mouse.play(map);
    for (const Button button : {Button::Up, Button::Up, Button::Down}) {
        rig.button(button, true);
        rig.frame();
        rig.frame();
        rig.button(button, false);
        rig.frame();
    }
    expect(rig.sent.turns == std::vector<int>{1, 1, -1} && rig.sent.clicks.empty(),
           "each press is one notch, however long it is held, and no click");
}

void aMappingTakenAwayLetsGo() {
    Rig rig;
    rig.button(Button::R1, true);
    rig.frame();
    rig.mouse.play({});
    expect(rig.mouse.bound(), "a click held as its mapping goes is still to be let go of");
    rig.frame();
    expect(rig.sent.clicks.back() == std::pair{MouseButton::Left, false} && !rig.mouse.bound(),
           "and then it is");
}

void aChordDoesNotClick() {
    Rig rig;
    rig.chords.setGame({input::ChordMapping{input::PadChord{Button::Select, Button::R1},
                                            input::PadOutput{Button::Start}}});
    rig.button(Button::Select, true);
    rig.button(Button::R1, true);
    rig.button(Button::R1, false);
    rig.button(Button::Select, false);
    rig.frame();
    rig.frame();
    expect(rig.sent.clicks.empty(), "Select + R1 is the chord's, not a click");
}

void aChordClicksWhileItsTriggerIsHeld() {
    Rig rig;
    const input::PadChord chord{Button::Guide, Button::B};
    input::ButtonMap map;
    expect(map.setChord(chord, MouseButton::Middle).empty(), "Guide + B clicks");
    rig.chords.setGame(map.chords());
    rig.mouse.play(map);
    expect(rig.mouse.bound(), "a chord that clicks needs the mouse");
    rig.button(Button::B, true);
    rig.button(Button::B, false);
    rig.frame();
    expect(rig.sent.clicks.empty(), "B alone does not click");
    rig.button(Button::Guide, true);
    rig.button(Button::B, true);
    rig.frame();
    rig.button(Button::Guide, false);
    rig.frame();
    expect(rig.sent.clicks ==
               std::vector<std::pair<MouseButton, bool>>{{MouseButton::Middle, true}},
           "the click is held with B, whatever Guide does");
    rig.button(Button::B, false);
    rig.frame();
    expect(rig.sent.clicks.back() == std::pair{MouseButton::Middle, false}, "and ends with it");
}

void aRefusedMouseIsTriedOncePerGame() {
    input::Shortcuts shortcuts;
    input::ChordSet chords{shortcuts};
    int opened = 0;
    PadMouse mouse{chords, [&opened]() -> std::unique_ptr<app::GameMouse> {
                       ++opened;
                       throw std::runtime_error{"no stage"};
                   }};
    input::ButtonMap map;
    expect(map.setStick(Stick::Left, input::StickMouse{}).empty(), "the left stick is the mouse");
    PadMouse::Pads pads;
    pads.axes["pad"].sticks.leftX = gamepad::virtualStick.max;
    PadMouse::Clock::time_point now{};
    for (int game = 1; game <= 2; ++game) {
        mouse.play(map);
        for (int i = 0; i < 3; ++i) {
            now += 16ms;
            mouse.follow(true, pads, picture, now);
        }
        expect(opened == game, "a mouse that cannot be had is asked for once a game");
        mouse.end();
    }
}

} // namespace

int main() try {
    aShownCursorIsPointed();
    aHiddenCursorIsMoved();
    buttonsClick();
    aPressTurnsTheWheelOneNotch();
    aMappingTakenAwayLetsGo();
    aChordDoesNotClick();
    aChordClicksWhileItsTriggerIsHeld();
    aRefusedMouseIsTriedOncePerGame();
    std::printf("pad_mouse: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
