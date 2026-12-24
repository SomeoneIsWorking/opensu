// One physical pad's events as the virtual Xbox 360 pad and openSU's controls see them.
#include "pad_translator.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include <linux/input-event-codes.h>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using namespace std::chrono_literals;
using opensu::gamepad::Button;
using opensu::gamepad::Chord;
using opensu::gamepad::ChordGate;
using opensu::gamepad::ChordTriggers;
using opensu::gamepad::Event;
using opensu::gamepad::Forwarding;
using opensu::gamepad::ForwardMap;
using opensu::gamepad::PadCapabilities;
using opensu::gamepad::PadEvent;
using opensu::gamepad::PadTranslator;
using opensu::test::expect;

using Events = std::vector<PadEvent>;

/// A DualSense's keys and axes through hid-playstation: 0..255 sticks and triggers, a hat d-pad.
PadCapabilities dualSense() {
    PadCapabilities caps;
    caps.keys = {BTN_SOUTH, BTN_EAST,   BTN_NORTH, BTN_WEST, BTN_TL,     BTN_TR,    BTN_TL2,
                 BTN_TR2,   BTN_SELECT, BTN_START, BTN_MODE, BTN_THUMBL, BTN_THUMBR};
    for (const auto axis : {ABS_X, ABS_Y, ABS_RX, ABS_RY, ABS_Z, ABS_RZ}) {
        caps.axes[static_cast<std::uint16_t>(axis)] = {0, 255};
    }
    caps.axes[ABS_HAT0X] = {-1, 1};
    caps.axes[ABS_HAT0Y] = {-1, 1};
    return caps;
}

/// A Switch Pro through hid-nintendo: d-pad buttons and digital triggers.
PadCapabilities switchPro() {
    PadCapabilities caps;
    caps.keys = {BTN_SOUTH, BTN_EAST,    BTN_NORTH,     BTN_WEST,      BTN_TL,
                 BTN_TR,    BTN_TL2,     BTN_TR2,       BTN_SELECT,    BTN_START,
                 BTN_MODE,  BTN_DPAD_UP, BTN_DPAD_DOWN, BTN_DPAD_LEFT, BTN_DPAD_RIGHT};
    for (const auto axis : {ABS_X, ABS_Y, ABS_RX, ABS_RY}) {
        caps.axes[static_cast<std::uint16_t>(axis)] = {-32767, 32767};
    }
    return caps;
}

struct Run {
    Events forward;
    std::vector<Event> controls;
};

constexpr ChordGate::Clock::time_point start{};

Run feed(PadTranslator& pad, const Events& in, ChordGate::Clock::time_point at = start) {
    Run run;
    for (const auto& event : in) {
        pad.translate(event, run.forward, run.controls, at);
    }
    return run;
}

/// Whether the virtual pad was given `code` at a value other than rest.
bool moved(const Run& run, std::uint16_t type, std::uint16_t code) {
    return std::ranges::any_of(run.forward, [type, code](const PadEvent& event) {
        return event.type == type && event.code == code && event.value != 0;
    });
}

/// Chords on a digital modifier (Guide) and an analogue one (L2).
ChordTriggers shippedChords() {
    return ChordTriggers{{Chord{Button::Guide, Button::A}, Chord{Button::L2, Button::Up},
                          Chord{Button::L2, Button::Down}, Chord{Button::L2, Button::Left}},
                         500ms};
}

bool reports(const Run& run, Button button, bool pressed) {
    for (const auto& event : run.controls) {
        if (event.kind == Event::Kind::Button && event.button == button &&
            event.pressed == pressed) {
            return true;
        }
    }
    return false;
}

/// Whether `button` was pressed as a left stick direction rather than a d-pad one.
bool fromStick(const Run& run, Button button) {
    return std::ranges::any_of(run.controls, [button](const Event& event) {
        return event.kind == Event::Kind::Button && event.button == button && event.pressed &&
               event.stick;
    });
}

void faceButtonsPassThrough() {
    PadTranslator pad{dualSense()};
    const auto run = feed(pad, {{EV_KEY, BTN_SOUTH, 1}, {EV_SYN, SYN_REPORT, 0}});
    expect(run.forward == Events{{EV_KEY, BTN_SOUTH, 1}, {EV_SYN, SYN_REPORT, 0}},
           "A is forwarded with its report");
    expect(reports(run, Button::A, true), "A is reported to opensu");
    const auto repeat = feed(pad, {{EV_KEY, BTN_SOUTH, 2}});
    expect(repeat.forward.empty() && repeat.controls.empty(), "autorepeat is dropped");
}

void aSonyPadsFacesAreByPosition() {
    PadCapabilities caps = dualSense();
    caps.positionalFaces = true;
    PadTranslator pad{caps};
    const auto square = feed(pad, {{EV_KEY, BTN_WEST, 1}, {EV_SYN, SYN_REPORT, 0}});
    expect(reports(square, Button::X, true), "Square is the west button, X");
    expect(moved(square, EV_KEY, BTN_X), "Square reaches the virtual pad as its X");
    const auto triangle = feed(pad, {{EV_KEY, BTN_NORTH, 1}, {EV_SYN, SYN_REPORT, 0}});
    expect(reports(triangle, Button::Y, true), "Triangle is the north button, Y");
    expect(moved(triangle, EV_KEY, BTN_Y), "Triangle reaches the virtual pad as its Y");

    PadTranslator xbox{dualSense()};
    expect(reports(feed(xbox, {{EV_KEY, BTN_X, 1}}), Button::X, true), "xpad's BTN_X is X");
}

void theAllysOwnButtons() {
    PadCapabilities ally = dualSense();
    ally.keys.insert({opensu::gamepad::gripLeft, opensu::gamepad::gripRight, KEY_PROG1, KEY_PROG2});
    PadTranslator pad{ally};
    Run run = feed(
        pad, {{EV_KEY, opensu::gamepad::gripRight, 1}, {EV_KEY, opensu::gamepad::gripLeft, 1}});
    expect(reports(run, Button::R4, true) && reports(run, Button::L4, true),
           "the kernel's grip buttons are the upper back buttons, M1 on the right");
    feed(pad, {{EV_KEY, opensu::gamepad::gripRight, 0}, {EV_KEY, opensu::gamepad::gripLeft, 0}});
    run = feed(pad, {{EV_KEY, KEY_PROG1, 1}, {EV_KEY, KEY_PROG1, 0}});
    expect(reports(run, Button::QuickMenu, true) && reports(run, Button::QuickMenu, false) &&
               !reports(run, Button::A, true) && run.forward.empty(),
           "the quick settings button is its own control, with no A and nothing for the game");
}
void aGuideLongPressIsOneSignal() {
    PadCapabilities ally = dualSense();
    ally.keys.insert(KEY_PROG2);
    PadTranslator pad{ally};
    const Run run = feed(pad, {{EV_KEY, KEY_PROG2, 1}, {EV_KEY, KEY_PROG2, 0}}, start);
    expect(run.controls.size() == 1 && run.controls[0].kind == Event::Kind::GuideHold &&
               run.controls[0].pressed && run.forward.empty(),
           "a Guide long press, down and up at once, is one signal and nothing for the game");
}

void quickSettingsChordsStayFromTheGame() {
    PadCapabilities ally = dualSense();
    ally.keys.insert({KEY_PROG1, KEY_PROG2});
    PadTranslator pad{ally};
    pad.setChords(ChordTriggers{
        {Chord{Button::QuickMenu, Button::Right}}, 500ms, {{Button::QuickMenu, 40ms}}});
    Run run = feed(pad, {{EV_KEY, KEY_PROG1, 1}, {EV_ABS, ABS_HAT0X, 1}});
    expect(run.forward.empty() && reports(run, Button::QuickMenu, true) &&
               reports(run, Button::Right, true),
           "quick settings + Right stays with openSU, which hears both");
    run = feed(pad, {{EV_KEY, KEY_PROG2, 1}, {EV_KEY, KEY_PROG2, 0}});
    expect(run.forward.empty(), "a Guide hold meanwhile lets nothing out");
    run = feed(pad, {{EV_ABS, ABS_HAT0X, 0}, {EV_KEY, KEY_PROG1, 0}}, start + 1s);
    expect(run.forward.empty(), "nor do the releases");
}

void aGuideTapForTheGame() {
    PadTranslator pad{dualSense()};
    Events forward;
    pad.tapGuide(start, forward);
    expect(forward == Events{{EV_KEY, BTN_MODE, 1}, {EV_SYN, SYN_REPORT, 0}} &&
               pad.tapEnds() > start,
           "Guide goes down on the virtual pad for a while");
    forward.clear();
    pad.endTap(forward);
    expect(forward == Events{{EV_KEY, BTN_MODE, 0}, {EV_SYN, SYN_REPORT, 0}} && !pad.tapEnds(),
           "and is let go");
}
void guideStaysWithOpenSU() {
    PadTranslator pad{dualSense()};
    const auto run = feed(pad, {{EV_KEY, BTN_MODE, 1}, {EV_KEY, BTN_MODE, 0}});
    expect(run.forward.empty(), "Guide never reaches the game");
    expect(reports(run, Button::Guide, true) && reports(run, Button::Guide, false),
           "Guide presses and releases are reported");
}

void axesRescale() {
    PadTranslator pad{dualSense()};
    const auto run = feed(pad, {{EV_ABS, ABS_X, 0}, {EV_ABS, ABS_RY, 255}, {EV_ABS, ABS_Z, 255}});
    expect(run.forward ==
               Events{{EV_ABS, ABS_X, -32768}, {EV_ABS, ABS_RY, 32767}, {EV_ABS, ABS_Z, 255}},
           "sticks span the virtual pad's 16-bit range, triggers its 8-bit one");
    expect(reports(run, Button::Left, true), "the left stick held left is Left");
    expect(fromStick(run, Button::Left), "and comes from the stick");
    const auto centre = feed(pad, {{EV_ABS, ABS_X, 128}});
    expect(reports(centre, Button::Left, false), "centring the stick releases Left");
    expect(pad.axes().sticks.rightY == 32767 && pad.axes().sticks.leftY == 0,
           "the sticks stand where the pad last put them");
}

void hatIsTheDpad() {
    PadTranslator pad{dualSense()};
    const auto run = feed(pad, {{EV_ABS, ABS_HAT0Y, -1}});
    expect(reports(run, Button::Up, true), "the hat up is Up");
    expect(!fromStick(run, Button::Up), "from the d-pad, not the stick");
}

void dpadButtonsBecomeHat() {
    PadTranslator pad{switchPro()};
    auto run = feed(pad, {{EV_KEY, BTN_DPAD_UP, 1}});
    expect(run.forward == Events{{EV_ABS, ABS_HAT0Y, -1}}, "d-pad up is the hat up");
    expect(reports(run, Button::Up, true), "and Up for opensu");
    run = feed(pad, {{EV_KEY, BTN_DPAD_DOWN, 1}, {EV_KEY, BTN_DPAD_UP, 0}});
    expect(run.forward == Events{{EV_ABS, ABS_HAT0Y, 0}, {EV_ABS, ABS_HAT0Y, 1}},
           "up and down together cancel, then down alone is down");
}

void digitalTriggersDriveAxes() {
    PadTranslator pad{switchPro()};
    const auto run = feed(pad, {{EV_KEY, BTN_TR2, 1}});
    expect(run.forward == Events{{EV_ABS, ABS_RZ, 255}}, "ZR pulls the right trigger fully");
    expect(reports(run, Button::R2, true), "and is R2 for opensu");
}

void chordsStayFromTheGame() {
    PadTranslator pad{switchPro()};
    pad.setChords(shippedChords());
    Run run = feed(pad, {{EV_KEY, BTN_MODE, 1}, {EV_KEY, BTN_SOUTH, 1}});
    expect(run.forward.empty(), "Guide + A sends no A to the game");
    expect(reports(run, Button::A, true), "opensu still hears the edges, to play the chord");
    run = feed(pad, {{EV_KEY, BTN_SOUTH, 0}, {EV_KEY, BTN_MODE, 0}}, start + 50ms);
    expect(run.forward.empty(), "nor its release");

    run = feed(pad, {{EV_KEY, BTN_TL2, 1}, {EV_KEY, BTN_DPAD_UP, 1}});
    expect(!moved(run, EV_ABS, ABS_Z) && !moved(run, EV_ABS, ABS_HAT0Y),
           "L2 + Up sends neither L2 nor Up");
    run = feed(pad, {{EV_KEY, BTN_DPAD_UP, 0}, {EV_KEY, BTN_TL2, 0}}, start + 50ms);
    expect(run.forward.empty(), "nor their releases");

    run = feed(pad, {{EV_KEY, BTN_SOUTH, 1}});
    expect(run.forward == Events{{EV_KEY, BTN_SOUTH, 1}},
           "a button no chord starts with is at once");
    feed(pad, {{EV_KEY, BTN_SOUTH, 0}});
}

void aLoneModifierIsATapOrNothing() {
    PadTranslator pad{switchPro()};
    pad.setChords(shippedChords());
    Run run = feed(pad, {{EV_KEY, BTN_TL2, 1}});
    expect(run.forward.empty(), "L2 waits to see whether a chord follows");
    run = feed(pad, {{EV_KEY, BTN_TL2, 0}}, start + 120ms);
    expect(run.forward == Events{{EV_ABS, ABS_Z, 255}} && pad.tapEnds() == start + 240ms,
           "released under the hold delay it is a tap, pressed as long as L2 was held");
    run = {};
    pad.endTap(run.forward);
    expect(run.forward == Events{{EV_ABS, ABS_Z, 0}, {EV_SYN, SYN_REPORT, 0}} && !pad.tapEnds(),
           "then let go, in a report of its own");
    feed(pad, {{EV_KEY, BTN_TL2, 1}}, start + 1s);
    run = feed(pad, {{EV_KEY, BTN_TL2, 0}}, start + 1s + 500ms);
    expect(run.forward.empty(), "held for the hold delay and released alone it is nothing");

    feed(pad, {{EV_KEY, BTN_TL2, 1}}, start + 2s);
    run = feed(pad, {{EV_KEY, BTN_SOUTH, 1}}, start + 2s + 10ms);
    expect(run.forward == Events{{EV_ABS, ABS_Z, 255}, {EV_KEY, BTN_SOUTH, 1}},
           "a button that is no chord with it lets L2 out first, then itself");
    run = feed(pad, {{EV_KEY, BTN_DPAD_UP, 1}}, start + 2s + 20ms);
    expect(run.forward == Events{{EV_ABS, ABS_HAT0Y, -1}}, "once let out, L2 starts no chord");
    run = feed(pad, {{EV_KEY, BTN_TL2, 0}}, start + 3s);
    expect(run.forward == Events{{EV_ABS, ABS_Z, 0}}, "and its release reaches the game");
}

void startIsAModifierWhenBound() {
    PadTranslator pad{switchPro()};
    pad.setChords(ChordTriggers{{Chord{Button::Start, Button::Y}}, 500ms});
    Run run = feed(pad, {{EV_KEY, BTN_START, 1}});
    expect(run.forward.empty(), "Start waits while it may start a chord");
    run = feed(pad, {{EV_KEY, BTN_START, 0}}, start + 80ms);
    expect(run.forward == Events{{EV_KEY, BTN_START, 1}} && pad.tapEnds() == start + 160ms,
           "a Start tap still reaches the game as Start, held as long as the player held it");
    run = feed(pad, {{EV_KEY, BTN_START, 1}}, start + 100ms);
    expect(run.forward.empty() && pad.tapEnds(), "a new press waits with the tap still down");
    run = feed(pad, {{EV_KEY, BTN_START, 0}}, start + 130ms);
    expect(run.forward == Events{{EV_KEY, BTN_START, 0},
                                 {EV_SYN, SYN_REPORT, 0},
                                 {EV_KEY, BTN_START, 1}} &&
               pad.tapEnds() == start + 160ms,
           "a second tap lets the first go, then presses again in the next report");
    run = {};
    pad.endTap(run.forward);
    expect(run.forward == Events{{EV_KEY, BTN_START, 0}, {EV_SYN, SYN_REPORT, 0}},
           "and is let go in its time");
    run = feed(pad, {{EV_KEY, BTN_START, 1}, {EV_KEY, BTN_WEST, 1}}, start + 1s);
    expect(run.forward.empty() && reports(run, Button::Y, true),
           "Start held + Y is the chord, and neither reaches the game");
    run = feed(pad, {{EV_KEY, BTN_WEST, 0}, {EV_KEY, BTN_START, 0}}, start + 1s + 50ms);
    expect(run.forward.empty(), "nor do their releases");
    feed(pad, {{EV_KEY, BTN_START, 1}}, start + 2s);
    run = feed(pad, {{EV_KEY, BTN_START, 0}}, start + 2s + 600ms);
    expect(run.forward.empty(), "Start held past the hold delay with no partner is nothing");
}

void analogueTriggersPressWithHysteresis() {
    PadTranslator pad{dualSense()};
    Run run = feed(pad, {{EV_ABS, ABS_Z, 100}});
    expect(run.forward == Events{{EV_ABS, ABS_Z, 100}} && run.controls.empty(),
           "a light pull moves the trigger and presses nothing");
    run = feed(pad, {{EV_ABS, ABS_Z, 140}});
    expect(reports(run, Button::L2, true), "past half its travel it is L2");
    run = feed(pad, {{EV_ABS, ABS_Z, 90}});
    expect(run.controls.empty() && run.forward == Events{{EV_ABS, ABS_Z, 90}},
           "easing off a little keeps it pressed");
    run = feed(pad, {{EV_ABS, ABS_Z, 70}});
    expect(reports(run, Button::L2, false), "under three tenths it is released");
    run = feed(pad, {{EV_ABS, ABS_RZ, 255}});
    expect(reports(run, Button::R2, true), "the right trigger is R2");
}

void analogueTriggersAreModifiers() {
    PadTranslator pad{dualSense()};
    pad.setChords(shippedChords());
    Run run = feed(pad, {{EV_ABS, ABS_Z, 100}, {EV_ABS, ABS_Z, 200}});
    expect(run.forward.empty() && reports(run, Button::L2, true),
           "a modifier trigger is kept from the game while it may start a chord");
    run = feed(pad, {{EV_ABS, ABS_HAT0Y, -1}, {EV_ABS, ABS_HAT0Y, 0}, {EV_ABS, ABS_Z, 0}});
    expect(run.forward.empty() && reports(run, Button::Up, true),
           "an analogue L2 + Up is a chord the game never sees");
    feed(pad, {{EV_ABS, ABS_Z, 200}});
    run = feed(pad, {{EV_KEY, BTN_SOUTH, 1}, {EV_ABS, ABS_Z, 180}});
    expect(run.forward ==
               Events{{EV_ABS, ABS_Z, 200}, {EV_KEY, BTN_SOUTH, 1}, {EV_ABS, ABS_Z, 180}},
           "let out by another button, the trigger reaches the game where it stands");
    run = feed(pad, {{EV_KEY, BTN_SOUTH, 0}, {EV_ABS, ABS_Z, 0}}, start + 2s);
    expect(run.forward == Events{{EV_KEY, BTN_SOUTH, 0}, {EV_ABS, ABS_Z, 0}}, "and follows it");
}

void restAndResume() {
    PadTranslator pad{dualSense()};
    feed(pad, {{EV_KEY, BTN_EAST, 1},
               {EV_ABS, ABS_HAT0X, 1},
               {EV_KEY, BTN_SOUTH, 1},
               {EV_KEY, BTN_SOUTH, 0}});
    expect(pad.rest() ==
               Events{{EV_KEY, BTN_EAST, 0}, {EV_ABS, ABS_HAT0X, 0}, {EV_SYN, SYN_REPORT, 0}},
           "rest releases only what is held");
    expect(pad.resume() == Events{{EV_ABS, ABS_HAT0X, 1}, {EV_SYN, SYN_REPORT, 0}},
           "resume restores held axes and leaves held keys up");
}

void unknownCodesDropped() {
    PadTranslator pad{dualSense()};
    const auto run = feed(pad, {{EV_MSC, MSC_SCAN, 4}, {EV_ABS, ABS_MT_POSITION_X, 3}});
    expect(run.forward.empty() && run.controls.empty(), "scan codes and touchpad stay behind");
}

void backButtonsAreMappable() {
    PadCapabilities elite = dualSense();
    elite.keys.insert(
        {BTN_TRIGGER_HAPPY5, BTN_TRIGGER_HAPPY6, BTN_TRIGGER_HAPPY7, BTN_TRIGGER_HAPPY8});
    PadTranslator pad{elite};
    Run run = feed(pad, {{EV_KEY, BTN_TRIGGER_HAPPY7, 1}});
    expect(run.forward.empty() && reports(run, Button::L4, true),
           "an Elite pad's P3 is L4, heard by opensu and sent to no game unmapped");
    feed(pad, {{EV_KEY, BTN_TRIGGER_HAPPY7, 0}});
    pad.setForwardMap(ForwardMap{{{Button::R4, {Button::B}}}, {}});
    run = feed(pad, {{EV_KEY, BTN_TRIGGER_HAPPY5, 1}});
    expect(run.forward == Events{{EV_KEY, BTN_EAST, 1}}, "R4 mapped to B reaches the game as B");
    run = feed(pad, {{EV_KEY, BTN_TRIGGER_HAPPY5, 0}});
    expect(run.forward == Events{{EV_KEY, BTN_EAST, 0}}, "and its release releases B");
}

void aButtonOrChordCanPressAKey() {
    PadTranslator pad{switchPro()};
    pad.setChords(shippedChords());
    ForwardMap map;
    map.buttons[Button::X] = {};
    map.keys[Button::X] = {KEY_ESC};
    map.chordKeys[Chord{Button::Select, Button::R1}] = {KEY_LEFTCTRL, KEY_S};
    pad.setForwardMap(map);
    Run run = feed(pad, {{EV_KEY, BTN_NORTH, 1}});
    expect(run.forward == Events{{EV_KEY, KEY_ESC, 1}}, "X mapped to Esc presses Esc, and no X");
    expect(reports(run, Button::X, true), "opensu still hears X");
    run = feed(pad, {{EV_KEY, BTN_NORTH, 0}});
    expect(run.forward == Events{{EV_KEY, KEY_ESC, 0}}, "and its release releases Esc");
    feed(pad, {{EV_KEY, BTN_SELECT, 1}});
    run = feed(pad, {{EV_KEY, BTN_TR, 1}}, start + 50ms);
    expect(run.forward == Events{{EV_KEY, KEY_LEFTCTRL, 1}, {EV_KEY, KEY_S, 1}},
           "Select + R1 holds Ctrl+S, Ctrl first");
    run = feed(pad, {{EV_KEY, BTN_TR, 0}}, start + 100ms);
    expect(std::ranges::count_if(run.forward,
                                 [](const PadEvent& event) {
                                     return event.value == 0 &&
                                            (event.code == KEY_LEFTCTRL || event.code == KEY_S);
                                 }) == 2,
           "releasing R1 lets Ctrl+S go");
    feed(pad, {{EV_KEY, BTN_SELECT, 0}}, start + 150ms);
}

void aMappedButtonSendsItsOutput() {
    PadTranslator pad{switchPro()};
    pad.setForwardMap(ForwardMap{{{Button::A, {Button::B}}, {Button::B, {}}}, {}});
    Run run = feed(pad, {{EV_KEY, BTN_SOUTH, 1}});
    expect(run.forward == Events{{EV_KEY, BTN_EAST, 1}}, "A mapped to B reaches the game as B");
    expect(reports(run, Button::A, true) && !reports(run, Button::B, true),
           "while " OPENSU_DISPLAY_NAME "'s own controls still hear A");
    run = feed(pad, {{EV_KEY, BTN_EAST, 1}});
    expect(run.forward.empty() && reports(run, Button::B, true),
           "B mapped to nothing sends nothing, and opensu still hears B");
    run = feed(pad, {{EV_KEY, BTN_SOUTH, 0}});
    expect(run.forward == Events{{EV_KEY, BTN_EAST, 0}}, "A's release releases B");
    feed(pad, {{EV_KEY, BTN_EAST, 0}});

    pad.setForwardMap(ForwardMap{{{Button::Up, {Button::A}}, {Button::L2, {Button::R2}}}, {}});
    run = feed(pad, {{EV_KEY, BTN_DPAD_UP, 1}, {EV_KEY, BTN_TL2, 1}});
    expect(run.forward == Events{{EV_KEY, BTN_SOUTH, 1}, {EV_ABS, ABS_RZ, 255}},
           "d-pad Up can send A and L2 can send R2, with no hat and no L2");
    expect(reports(run, Button::Up, true) && reports(run, Button::L2, true),
           "and opensu hears Up and L2");
    feed(pad, {{EV_KEY, BTN_DPAD_UP, 0}, {EV_KEY, BTN_TL2, 0}});

    pad.setForwardMap({});
    run = feed(pad, {{EV_KEY, BTN_SOUTH, 1}});
    expect(run.forward == Events{{EV_KEY, BTN_SOUTH, 1}}, "with no map A is A again");
}

void aMappedTriggerKeepsItsTravel() {
    PadTranslator pad{dualSense()};
    pad.setForwardMap(ForwardMap{{{Button::L2, {Button::R2}}, {Button::R2, {Button::L2}}}, {}});
    const Run run = feed(pad, {{EV_ABS, ABS_Z, 100}, {EV_ABS, ABS_RZ, 255}});
    expect(run.forward == Events{{EV_ABS, ABS_RZ, 100}, {EV_ABS, ABS_Z, 255}},
           "swapped triggers carry their travel to the other side");
}

void aStilledStickStaysCentred() {
    PadTranslator pad{switchPro()};
    feed(pad, {{EV_ABS, ABS_X, 32767}, {EV_ABS, ABS_RX, 32767}, {EV_KEY, BTN_SOUTH, 1}});
    ForwardMap map;
    map.stilled = {opensu::gamepad::Stick::Left};
    map.buttons[Button::A] = {Button::B};
    expect(pad.setForwardMap(map) ==
               Events{{EV_KEY, BTN_SOUTH, 0}, {EV_ABS, ABS_X, 0}, {EV_SYN, SYN_REPORT, 0}},
           "a map set with the left stick pushed and A held centres the one and lets the other go");
    Run run = feed(pad, {{EV_ABS, ABS_X, -32767}, {EV_ABS, ABS_Y, 20000}});
    expect(run.forward.empty() && fromStick(run, Button::Left),
           "the left stick then moves nothing in the game, and opensu still hears it");
    expect(pad.axes().sticks.leftX == -32768, "and still reads where it stands");
    run = feed(pad, {{EV_ABS, ABS_RX, -32767}});
    expect(run.forward == Events{{EV_ABS, ABS_RX, -32768}}, "the right stick is itself");
    const Events back = pad.setForwardMap({});
    expect(std::ranges::find(back, PadEvent{EV_ABS, ABS_X, -32768}) != back.end(),
           "taking the map away gives the game the stick where it stands");
}

void guideIsNeverMapped() {
    PadTranslator pad{dualSense()};
    pad.setForwardMap(ForwardMap{{{Button::Guide, {Button::A}}}, {}});
    const Run run = feed(pad, {{EV_KEY, BTN_MODE, 1}, {EV_KEY, BTN_MODE, 0}});
    expect(run.forward.empty() && reports(run, Button::Guide, true),
           "Guide sends nothing to the game whatever the map says");
}

void aChordSendsGuideToTheGame() {
    PadTranslator pad{dualSense()};
    pad.setChords(shippedChords());
    pad.setForwardMap(ForwardMap{{}, {{Chord{Button::Guide, Button::Y}, {Button::Guide}}}});
    Run run = feed(pad, {{EV_KEY, BTN_MODE, 1}, {EV_KEY, BTN_WEST, 1}}, start);
    expect(run.forward == Events{{EV_KEY, BTN_MODE, 1}},
           "Guide + Y presses Guide on the virtual pad, and no Y");
    run = feed(pad, {{EV_KEY, BTN_WEST, 0}}, start + 50ms);
    expect(run.forward == Events{{EV_KEY, BTN_MODE, 0}}, "releasing Y releases it");
    run = feed(pad, {{EV_KEY, BTN_MODE, 0}}, start + 100ms);
    expect(run.forward.empty(), "Guide's own release is swallowed with the chord");
    run = feed(pad, {{EV_KEY, BTN_MODE, 1}, {EV_KEY, BTN_MODE, 0}}, start + 1s);
    expect(!moved(run, EV_KEY, BTN_MODE), "a Guide tap still stays with opensu");
}

void startAndSelectHeldAreGuide() {
    PadTranslator pad{dualSense()};
    pad.setChords(shippedChords());
    pad.setForwardMap(ForwardMap{{}, {{Chord{Button::Guide, Button::Y}, {Button::Guide}}}});
    Run run = feed(pad, {{EV_KEY, BTN_START, 1}, {EV_KEY, BTN_SELECT, 1}}, start);
    expect(!reports(run, Button::Guide, true), "Start and Select alone are no Guide yet");
    run = feed(pad, {{EV_KEY, BTN_SELECT, 0}}, start + 1500ms);
    expect(reports(run, Button::Guide, true) && reports(run, Button::Guide, false),
           "let go after the hold, however long, they are a Guide tap");
    expect(!moved(run, EV_KEY, BTN_MODE), "and that Guide stays with opensu");
    feed(pad, {{EV_KEY, BTN_START, 0}}, start + 1600ms);
    feed(pad, {{EV_KEY, BTN_START, 1}, {EV_KEY, BTN_SELECT, 1}}, start + 2s);
    run = feed(pad, {{EV_KEY, BTN_WEST, 1}}, start + 3s);
    expect(run.forward == Events{{EV_KEY, BTN_MODE, 1}},
           "Y while they stand in for Guide presses Guide on the virtual pad, as Guide + Y does");
}

void everyProgramGetsGuideAndTheBackButtons() {
    PadCapabilities elite = dualSense();
    elite.keys.insert({BTN_TRIGGER_HAPPY5, BTN_TRIGGER_HAPPY7});
    PadTranslator pad{elite, Forwarding::Everything};
    Run run = feed(pad, {{EV_KEY, BTN_MODE, 1}, {EV_SYN, SYN_REPORT, 0}});
    expect(run.forward == Events{{EV_KEY, BTN_MODE, 1}, {EV_SYN, SYN_REPORT, 0}},
           "Guide reaches every program's virtual pad");
    expect(reports(run, Button::Guide, true), "and is still heard");
    run = feed(pad, {{EV_KEY, BTN_MODE, 0}});
    expect(run.forward == Events{{EV_KEY, BTN_MODE, 0}}, "as is its release");
    run = feed(pad, {{EV_KEY, BTN_TRIGGER_HAPPY7, 1}});
    expect(run.forward == Events{{EV_KEY, BTN_TRIGGER_HAPPY7, 1}},
           "a back button reaches it as the paddle it is");
    feed(pad, {{EV_KEY, BTN_TRIGGER_HAPPY7, 0}});
    feed(pad, {{EV_KEY, BTN_START, 1}, {EV_KEY, BTN_SELECT, 1}}, start);
    run = feed(pad, {{EV_KEY, BTN_SELECT, 0}}, start + 1500ms);
    expect(reports(run, Button::Guide, true) && !moved(run, EV_KEY, BTN_MODE) &&
               run.forward == Events{{EV_KEY, BTN_SELECT, 0}},
           "Start and Select held are Guide to openSU, while the program gets them as they are");
}

void aGameChordHoldsItsButtons() {
    PadTranslator pad{switchPro()};
    pad.setChords(shippedChords());
    pad.setForwardMap(
        ForwardMap{{}, {{Chord{Button::Select, Button::R1}, {Button::Select, Button::Start}}}});
    Run run = feed(pad, {{EV_KEY, BTN_SELECT, 1}});
    expect(run.forward.empty(), "Select waits: a game chord starts with it");
    run = feed(pad, {{EV_KEY, BTN_TR, 1}}, start + 50ms);
    expect(run.forward == Events{{EV_KEY, BTN_SELECT, 1}, {EV_KEY, BTN_START, 1}},
           "Select + R1 holds Select and Start on the virtual pad, and no R1");
    expect(reports(run, Button::R1, true), "opensu hears every edge");
    run = feed(pad, {{EV_KEY, BTN_TR, 0}}, start + 100ms);
    expect(run.forward == Events{{EV_KEY, BTN_SELECT, 0}, {EV_KEY, BTN_START, 0}},
           "releasing R1 releases them");
    run = feed(pad, {{EV_KEY, BTN_SELECT, 0}}, start + 150ms);
    expect(run.forward.empty(), "and Select's own release is swallowed with the chord");
    run = feed(pad, {{EV_KEY, BTN_MODE, 1}, {EV_KEY, BTN_SOUTH, 1}}, start + 1s);
    expect(run.forward.empty(), "the shell's chords stay kept from the game beside the game's");
    feed(pad, {{EV_KEY, BTN_SOUTH, 0}, {EV_KEY, BTN_MODE, 0}}, start + 1s);
}

void theStickPlaysNoGameChord() {
    PadTranslator pad{dualSense()};
    pad.setChords(ChordTriggers{{}, 500ms});
    pad.setForwardMap(ForwardMap{{}, {{Chord{Button::L2, Button::Up}, {Button::Select}}}});
    feed(pad, {{EV_ABS, ABS_Z, 255}});
    Run run = feed(pad, {{EV_ABS, ABS_Y, 0}}, start + 50ms);
    expect(fromStick(run, Button::Up) && !moved(run, EV_KEY, BTN_SELECT),
           "walking with the stick while L2 is held plays no L2 + Up");
    run = feed(pad, {{EV_ABS, ABS_HAT0Y, -1}}, start + 100ms);
    expect(run.forward == Events{{EV_KEY, BTN_SELECT, 1}}, "the d-pad's Up plays it");
    run = feed(pad, {{EV_ABS, ABS_Y, 128}}, start + 150ms);
    expect(!moved(run, EV_ABS, ABS_HAT0Y) && !moved(run, EV_KEY, BTN_SELECT),
           "the stick let go neither ends the chord nor sends the game the d-pad's Up");
    run = feed(pad, {{EV_ABS, ABS_HAT0Y, 0}}, start + 200ms);
    expect(run.forward == Events{{EV_KEY, BTN_SELECT, 0}}, "the d-pad let go ends it");
}

void aMappedStartTapSendsItsOutput() {
    // Start sends X and starts a game chord: a tap is Start's mapped press, X.
    PadTranslator pad{switchPro()};
    pad.setChords(ChordTriggers{{}, 500ms});
    pad.setForwardMap(ForwardMap{{{Button::Start, {Button::X}}},
                                 {{Chord{Button::Start, Button::A}, {Button::Select}}}});
    feed(pad, {{EV_KEY, BTN_START, 1}});
    Run run = feed(pad, {{EV_KEY, BTN_START, 0}}, start + 80ms);
    pad.endTap(run.forward);
    expect(run.forward ==
               Events{{EV_KEY, BTN_NORTH, 1}, {EV_KEY, BTN_NORTH, 0}, {EV_SYN, SYN_REPORT, 0}},
           "a Start tap reaches the game as X, and never as Start");
    feed(pad, {{EV_KEY, BTN_START, 1}}, start + 1s);
    run = feed(pad, {{EV_KEY, BTN_SOUTH, 1}}, start + 1s + 50ms);
    expect(run.forward == Events{{EV_KEY, BTN_SELECT, 1}}, "Start + A sends the chord's Select");
    run = feed(pad, {{EV_KEY, BTN_SOUTH, 0}, {EV_KEY, BTN_START, 0}}, start + 1s + 100ms);
    expect(run.forward == Events{{EV_KEY, BTN_SELECT, 0}}, "and nothing else on release");
    feed(pad, {{EV_KEY, BTN_START, 1}}, start + 2s);
    run = feed(pad, {{EV_KEY, BTN_SOUTH, 1}}, start + 2s + 600ms);
    expect(run.forward == Events{{EV_KEY, BTN_SELECT, 1}}, "a chord still plays after a long hold");
    feed(pad, {{EV_KEY, BTN_SOUTH, 0}, {EV_KEY, BTN_START, 0}}, start + 3s);
    feed(pad, {{EV_KEY, BTN_START, 1}}, start + 4s);
    run = feed(pad, {{EV_KEY, BTN_START, 0}}, start + 4s + 600ms);
    expect(run.forward.empty(), "Start held long and released alone sends nothing");
}

} // namespace

/// The ROG Ally's pad as InputPlumber presents it: xpad's ranges.
PadCapabilities allyPad() {
    PadCapabilities caps;
    caps.keys = {BTN_SOUTH, BTN_EAST, BTN_NORTH, BTN_WEST, BTN_TL, BTN_TR, BTN_SELECT, BTN_START};
    for (const auto axis : {ABS_X, ABS_Y, ABS_RX, ABS_RY}) {
        caps.axes[static_cast<std::uint16_t>(axis)] = {-32768, 32767};
    }
    caps.axes[ABS_Z] = {0, 255};
    caps.axes[ABS_RZ] = {0, 255};
    return caps;
}

/// The left stick's x as last given to the virtual pad.
std::int32_t lastLeftX(const Run& run) {
    std::int32_t x = 0;
    for (const PadEvent& event : run.forward) {
        if (event.type == EV_ABS && event.code == ABS_X) {
            x = event.value;
        }
    }
    return x;
}

void hallCorrectionTakesOutTheTriggerPull() {
    // The left trigger held, the untouched left stick read 0.43 to the left.
    const Events pulled{{EV_ABS, ABS_Z, 255}, {EV_ABS, ABS_X, -14090}};
    PadTranslator plain{allyPad()};
    expect(lastLeftX(feed(plain, pulled)) == -14090,
           "without a measured pull the pull reaches the game");
    PadTranslator ally{allyPad()};
    opensu::gamepad::PadCalibration pull;
    pull.triggerPullX = opensu::gamepad::HallTerms{}.triggerPullX;
    ally.setCalibration(pull);
    expect(lastLeftX(feed(ally, pulled)) == 0,
           "with one the stick the trigger pulled reads centred");
    expect(lastLeftX(feed(ally, {{EV_ABS, ABS_X, 32767}})) == 32767,
           "a full push still reaches the edge");
    // The stick held fully left reads its end whether or not the trigger pulls it further.
    expect(lastLeftX(feed(ally, {{EV_ABS, ABS_X, -32768}})) == -32767,
           "a full push left stays at the left edge with the trigger pulled");
    // Measured on an Ally (2026-11-27), its calibrated pull -0.12: held at -0.532, a full pull
    // read -0.663.
    PadTranslator measured{allyPad()};
    opensu::gamepad::PadCalibration small;
    small.axes[ABS_X] = {-32767, 0, 32767};
    small.triggerPullX = -0.12f;
    measured.setCalibration(small);
    const std::int32_t held =
        lastLeftX(feed(measured, {{EV_ABS, ABS_Z, 255}, {EV_ABS, ABS_X, -21729}}));
    const double deadzone = opensu::gamepad::HallTerms{}.leftDeadzone;
    expect(std::abs(held - std::lround(-(0.663 - 0.12 - deadzone) / (1.0 - deadzone) * 32767)) <=
               40,
           "away from the left edge the pull comes out whole");
    expect(lastLeftX(feed(measured, {{EV_ABS, ABS_X, -32768}})) == -32767,
           "and the left edge stays the edge");
}

/// The last value the virtual pad got on `code`.
std::int32_t lastOn(const Run& run, std::uint16_t code) {
    std::int32_t value = 0;
    for (const PadEvent& event : run.forward) {
        if (event.type == EV_ABS && event.code == code) {
            value = event.value;
        }
    }
    return value;
}

void calibrationStretchesAShortStickAndTrigger() {
    // The Ally measured: its right stick rests at 2700 and stops at -26000 to the left, its right
    // trigger ends at 228.
    opensu::gamepad::PadCalibration measured;
    measured.axes[ABS_RX] = {-26000, 2700, 32767};
    measured.axes[ABS_RZ] = {0, 0, 228};
    PadTranslator ally{allyPad()};
    ally.setCalibration(measured);
    expect(lastOn(feed(ally, {{EV_ABS, ABS_RX, 2700}}), ABS_RX) == 0, "its rest reads centred");
    expect(lastOn(feed(ally, {{EV_ABS, ABS_RX, -26000}}), ABS_RX) == -32768,
           "its short end reaches full travel");
    expect(lastOn(feed(ally, {{EV_ABS, ABS_RX, 32767}}), ABS_RX) == 32767,
           "its other end stays full travel");
    expect(lastOn(feed(ally, {{EV_ABS, ABS_RZ, 228}}), ABS_RZ) == 255,
           "the trigger's end is a full pull");
    expect(ally.axes().raw.value.at(ABS_RZ) == 228, "the raw reading stays as the pad read it");
    PadTranslator plain{allyPad()};
    expect(lastOn(feed(plain, {{EV_ABS, ABS_RZ, 228}}), ABS_RZ) == 228,
           "without a calibration the trigger reads as reported");
}

void captureMeasuresWhatWasSwept() {
    using opensu::gamepad::RawAxes;
    RawAxes raw;
    raw.range = {opensu::gamepad::AxisRange{-32768, 32767},
                 {-32768, 32767},
                 {0, 255},
                 {-32768, 32767},
                 {-32768, 32767},
                 {0, 255}};
    opensu::gamepad::CalibrationCapture capture;
    raw.value = {-3000, -1800, 0, 2700, 0, 0};
    capture.still(raw, opensu::gamepad::PadPart::Sticks);
    capture.still(raw, opensu::gamepad::PadPart::Triggers);
    for (const std::array<std::int32_t, 6> value :
         {std::array<std::int32_t, 6>{32767, 32767, 0, -26000, 32767, 0},
          std::array<std::int32_t, 6>{-32768, -32768, 0, 32767, -32768, 228}}) {
        raw.value = value;
        capture.sweep(raw, opensu::gamepad::PadPart::Sticks);
        capture.sweep(raw, opensu::gamepad::PadPart::Triggers);
    }
    const opensu::gamepad::PadCalibration result = capture.result();
    expect(result.axes.at(ABS_RX).rest == 2700, "a stick's rest is where it was left");
    expect(result.axes.at(ABS_RX).low > -26000 && result.axes.at(ABS_RX).low < -24000,
           "its end is brought a little in, so a full push always reaches it");
    expect(result.axes.at(ABS_RZ).high == 205,
           "the right trigger's end is a tenth short of its pull, so it reaches full travel first");
    expect(!result.axes.contains(ABS_Z), "the left trigger never pulled is left out");
    expect(capture.missed() == std::vector<std::string>{"left trigger"}, "and named as missed");
}

void eachStepMeasuresTheOtherPartsRest() {
    using opensu::gamepad::PadPart;
    using opensu::gamepad::RawAxes;
    RawAxes raw;
    raw.range = {opensu::gamepad::AxisRange{-32768, 32767},
                 {-32768, 32767},
                 {0, 255},
                 {-32768, 32767},
                 {-32768, 32767},
                 {0, 255}};
    opensu::gamepad::CalibrationCapture capture;
    // The sticks step: they start off centre and go round; the triggers rest at 10.
    for (const std::array<std::int32_t, 6> value :
         {std::array<std::int32_t, 6>{1200, -800, 10, 0, 0, 10},
          std::array<std::int32_t, 6>{32767, 32767, 10, 32767, 32767, 10},
          std::array<std::int32_t, 6>{-32768, -32768, 10, -32768, -32768, 10}}) {
        raw.value = value;
        capture.sweep(raw, PadPart::Sticks);
        capture.still(raw, PadPart::Triggers);
    }
    opensu::gamepad::PadCalibration result = capture.result();
    expect(result.axes.at(ABS_X).rest == 1200 && !result.axes.contains(ABS_Z),
           "after the sticks step a stick rests where its sweep began, the triggers not yet "
           "measured");
    // The triggers step: the sticks left alone at 900 across.
    for (const std::array<std::int32_t, 6> value :
         {std::array<std::int32_t, 6>{900, -500, 255, 0, 0, 240},
          std::array<std::int32_t, 6>{900, -500, 10, 0, 0, 10}}) {
        raw.value = value;
        capture.sweep(raw, PadPart::Triggers);
        capture.still(raw, PadPart::Sticks);
    }
    result = capture.result();
    expect(result.axes.at(ABS_X).rest == 900 && result.axes.at(ABS_Z).rest == 10 &&
               result.axes.at(ABS_RZ).high > 200,
           "the triggers step measures the sticks' rests, and the triggers' ends over the rests "
           "the sticks step measured");
}

void aGateBringsTheStickOntoTheCircle() {
    using opensu::gamepad::PadPart;
    using opensu::gamepad::RawAxes;
    RawAxes raw;
    raw.range = {opensu::gamepad::AxisRange{-32768, 32767},
                 {-32768, 32767},
                 {0, 255},
                 {-32768, 32767},
                 {-32768, 32767},
                 {0, 255}};
    // A right stick that reaches its ends on the axes but only 0.8 of the way at 135 degrees.
    const auto reach = [](double degrees) {
        return 1.0 - 0.2 * std::max(0.0, 1.0 - std::abs(degrees - 135.0) / 30.0);
    };
    const auto at = [&](double degrees, double share) {
        const double turn = degrees * std::numbers::pi / 180.0;
        return std::pair{
            static_cast<std::int32_t>(std::lround(share * reach(degrees) * std::cos(turn) * 32767)),
            static_cast<std::int32_t>(
                std::lround(share * reach(degrees) * std::sin(turn) * 32767))};
    };
    opensu::gamepad::CalibrationCapture capture;
    raw.value = {0, 0, 0, 0, 0, 0};
    capture.sweep(raw, PadPart::Sticks);
    for (int step = 0; step < 720; ++step) {
        const auto [x, y] = at(step / 2.0, 1.0);
        raw.value = {x, y, 0, x, y, 0};
        capture.sweep(raw, PadPart::Sticks);
        // Now and then the sweep forces the stick past its rim up and to the left.
        if (step / 2.0 > 215.0 && step / 2.0 < 235.0 && step % 4 == 0) {
            const auto [hardX, hardY] = at(step / 2.0, 1.15);
            raw.value = {hardX, hardY, 0, hardX, hardY, 0};
            capture.sweep(raw, PadPart::Sticks);
        }
    }
    const opensu::gamepad::PadCalibration result = capture.result();
    expect(result.gates[1].size() == opensu::gamepad::gateDirections,
           "a stick swept round its edge has a gate");
    PadTranslator pad{allyPad()};
    pad.setCalibration(result);
    const auto radius = [&](double degrees, double share) {
        const auto [x, y] = at(degrees, share);
        const Run run = feed(pad, {{EV_ABS, ABS_RX, x}, {EV_ABS, ABS_RY, y}});
        std::int32_t outX = 0;
        std::int32_t outY = 0;
        for (const PadEvent& event : run.forward) {
            outX = event.type == EV_ABS && event.code == ABS_RX ? event.value : outX;
            outY = event.type == EV_ABS && event.code == ABS_RY ? event.value : outY;
        }
        return std::hypot(outX, outY) / 32767.0;
    };
    expect(radius(135.0, 1.0) > 0.98, "the short diagonal pushed to its edge reaches the circle");
    const double nearAxis = radius(350.0, 1.0);
    expect(nearAxis <= 1.0 && nearAxis > 0.98,
           "a push near an axis reaches the circle and stays on it");
    const double alongAxis = radius(0.0, 1.0);
    expect(alongAxis <= 1.0 && alongAxis > 0.98, "and so does one along it");
    expect(radius(225.0, 1.0) > 0.98,
           "a push to the rim reaches the circle where the sweep forced the stick past it");
    expect(std::abs(radius(135.0, 0.5) - 0.5 / 0.88) < 0.03,
           "half way along the short diagonal reads half way, over the stick's reach");
}

void captureMeasuresTheTriggersPull() {
    using opensu::gamepad::RawAxes;
    RawAxes raw;
    raw.range = {opensu::gamepad::AxisRange{-32768, 32767},
                 {-32768, 32767},
                 {0, 255},
                 {-32768, 32767},
                 {-32768, 32767},
                 {0, 255}};
    opensu::gamepad::CalibrationCapture capture;
    raw.value = {0, 0, 0, 0, 0, 0};
    capture.still(raw, opensu::gamepad::PadPart::Sticks);
    capture.still(raw, opensu::gamepad::PadPart::Triggers);
    for (const std::array<std::int32_t, 6> value :
         {std::array<std::int32_t, 6>{30000, 32767, 0, 32767, 32767, 255},
          std::array<std::int32_t, 6>{-30000, -32768, 220, -32768, -32768, 0}}) {
        raw.value = value;
        capture.sweep(raw, opensu::gamepad::PadPart::Sticks);
        capture.sweep(raw, opensu::gamepad::PadPart::Triggers);
    }
    // Held down, the circle moves 9000 left and its left end stops at the axis' limit.
    for (const std::array<std::int32_t, 6> value :
         {std::array<std::int32_t, 6>{32767, 0, 100, 0, 0, 0},
          std::array<std::int32_t, 6>{-32768, 0, 220, 0, 0, 0},
          std::array<std::int32_t, 6>{21000, 0, 218, 0, 0, 0}}) {
        raw.value = value;
        capture.pull(raw);
    }
    const std::optional<float> pull = capture.result().triggerPullX;
    expect(pull && *pull > -0.31f && *pull < -0.29f,
           "the pull is the uncut end's shift, and a half pressed trigger does not count");
    expect(capture.missed().empty(), "nothing is missed");
    opensu::gamepad::CalibrationCapture shy;
    shy.still(raw, opensu::gamepad::PadPart::Triggers);
    raw.value = {0, 0, 0, 0, 0, 0};
    shy.pull(raw);
    const std::vector<std::string> missed = shy.missed();
    expect(!shy.result().triggerPullX &&
               std::ranges::find(missed, "the left trigger's pull on the left stick") !=
                   missed.end(),
           "a pull step with nothing measured is named as missed");
}

void calibrationTakesTheHallTermsPlace() {
    opensu::gamepad::PadCalibration measured;
    measured.axes[ABS_X] = {-30000, 0, 30000};
    measured.axes[ABS_Z] = {0, 0, 220};
    measured.axes[ABS_RX] = {-30000, 2700, 32767};
    measured.triggerPullX = -0.3f;
    PadTranslator ally{allyPad()};
    ally.setCalibration(measured);
    expect(lastOn(feed(ally, {{EV_ABS, ABS_Z, 220}, {EV_ABS, ABS_X, -9000}}), ABS_X) == 0,
           "the measured pull is taken off");
    expect(ally.axes().sticks.leftX == 0, "and a remote host reads the sticks corrected too");
    PadTranslator plain{allyPad()};
    measured.triggerPullX.reset();
    plain.setCalibration(measured);
    expect(lastOn(feed(plain, {{EV_ABS, ABS_Z, 220}, {EV_ABS, ABS_X, -9000}}), ABS_X) < 0,
           "without a measured pull nothing is taken off");
    measured.triggerPullX = -0.3f;
    plain.setCalibration(measured);
    expect(lastOn(feed(plain, {{EV_ABS, ABS_Z, 0}, {EV_ABS, ABS_RX, 2700}}), ABS_RX) == 0,
           "a calibrated stick's rest is not taken off a second time");
}

void aMeasuredPullKeepsTheDiagonals() {
    // An Elite 2 whose third step measured a small pull: its diagonals still reach the circle.
    opensu::gamepad::PadCalibration elite;
    elite.axes[ABS_X] = {-32767, 0, 32767};
    elite.axes[ABS_Y] = {-32767, 0, 32767};
    elite.triggerPullX = -0.05f;
    PadTranslator pad{allyPad()};
    pad.setCalibration(elite);
    const auto diagonal = static_cast<std::int32_t>(std::lround(32767 / std::numbers::sqrt2));
    const Run run = feed(pad, {{EV_ABS, ABS_X, diagonal}, {EV_ABS, ABS_Y, diagonal}});
    const double radius = std::hypot(lastOn(run, ABS_X), lastOn(run, ABS_Y)) / 32767.0;
    expect(radius > 0.99 && radius < 1.001, "a full diagonal push reaches the circle");
}

int main() try {
    faceButtonsPassThrough();
    aSonyPadsFacesAreByPosition();
    guideStaysWithOpenSU();
    theAllysOwnButtons();
    aGuideLongPressIsOneSignal();
    quickSettingsChordsStayFromTheGame();
    aGuideTapForTheGame();
    axesRescale();
    hatIsTheDpad();
    dpadButtonsBecomeHat();
    digitalTriggersDriveAxes();
    chordsStayFromTheGame();
    aLoneModifierIsATapOrNothing();
    startIsAModifierWhenBound();
    analogueTriggersPressWithHysteresis();
    analogueTriggersAreModifiers();
    restAndResume();
    unknownCodesDropped();
    backButtonsAreMappable();
    aButtonOrChordCanPressAKey();
    aMappedButtonSendsItsOutput();
    aMappedTriggerKeepsItsTravel();
    aStilledStickStaysCentred();
    guideIsNeverMapped();
    aChordSendsGuideToTheGame();
    startAndSelectHeldAreGuide();
    everyProgramGetsGuideAndTheBackButtons();
    aGameChordHoldsItsButtons();
    theStickPlaysNoGameChord();
    aMappedStartTapSendsItsOutput();
    hallCorrectionTakesOutTheTriggerPull();
    calibrationStretchesAShortStickAndTrigger();
    captureMeasuresWhatWasSwept();
    eachStepMeasuresTheOtherPartsRest();
    captureMeasuresTheTriggersPull();
    aGateBringsTheStickOntoTheCircle();
    calibrationTakesTheHallTermsPlace();
    aMeasuredPullKeepsTheDiagonals();
    std::printf("pad_translator: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
