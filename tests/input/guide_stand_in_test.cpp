// Start and Select held together stand in for Guide: once, after the hold, from the pad that held
// them, released when either is let go; everything else passes as it came.
#include "input/guide_stand_in.hpp"

#include <algorithm>
#include <cstdio>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using paintedwall::gamepad::Button;
using paintedwall::gamepad::Event;
using paintedwall::input::GuideStandIn;
using paintedwall::input::guideStandInHold;
using paintedwall::test::expect;
using Clock = GuideStandIn::Clock;

Event edge(Button button, bool pressed, const char* source = "pad1") {
    return Event{.kind = Event::Kind::Button,
                 .button = button,
                 .pressed = pressed,
                 .device = {},
                 .source = source};
}

long guides(const std::vector<Event>& events, bool pressed) {
    return std::ranges::count_if(events, [pressed](const Event& event) {
        return event.button == Button::Guide && event.pressed == pressed;
    });
}

void heldTogetherIsGuide() {
    GuideStandIn standIn;
    const Clock::time_point t0{};
    std::vector<Event> out = standIn.feed({edge(Button::Start, true)}, t0);
    expect(out.size() == 1 && guides(out, true) == 0, "Start alone passes and is not Guide");
    out = standIn.feed({edge(Button::Select, true)}, t0 + std::chrono::milliseconds{50});
    expect(out.size() == 1 && guides(out, true) == 0, "Select passes; the hold has only begun");
    out = standIn.feed({}, t0 + std::chrono::milliseconds{50} + guideStandInHold / 2);
    expect(out.empty(), "nothing before the hold is reached");
    out = standIn.feed({}, t0 + std::chrono::milliseconds{50} + guideStandInHold);
    expect(guides(out, true) == 1 && out.front().source == "pad1",
           "the hold reached is one Guide press, from the pad that held them");
    out = standIn.feed({}, t0 + std::chrono::seconds{5});
    expect(out.empty(), "holding on presses Guide no more");
    out = standIn.feed({edge(Button::Select, false)}, t0 + std::chrono::seconds{6});
    expect(out.size() == 2 && guides(out, false) == 1, "letting go releases Guide after Select's");
    out = standIn.feed({edge(Button::Start, false)}, t0 + std::chrono::seconds{7});
    expect(out.size() == 1 && guides(out, false) == 0, "Guide is released once");
}

void shortTogetherOrApartIsNot() {
    GuideStandIn standIn;
    const Clock::time_point t0{};
    std::vector<Event> out =
        standIn.feed({edge(Button::Start, true), edge(Button::Select, true)}, t0);
    out = standIn.feed({edge(Button::Select, false)}, t0 + guideStandInHold / 2);
    out = standIn.feed({}, t0 + guideStandInHold * 2);
    expect(guides(out, true) == 0, "a short press of both is no Guide");
    out = standIn.feed({edge(Button::Select, true, "pad2")}, t0 + guideStandInHold * 3);
    out = standIn.feed({}, t0 + guideStandInHold * 5);
    expect(guides(out, true) == 0, "Start on one pad and Select on another are no Guide");
}

void aPadThatLeavesLetsGo() {
    GuideStandIn standIn;
    const Clock::time_point t0{};
    static_cast<void>(standIn.feed({edge(Button::Start, true), edge(Button::Select, true)}, t0));
    static_cast<void>(standIn.feed({}, t0 + guideStandInHold));
    const std::vector<Event> out =
        standIn.feed({Event{.kind = Event::Kind::Disconnected, .device = "pad", .source = "pad1"}},
                     t0 + guideStandInHold * 2);
    expect(guides(out, false) == 1, "a pad that leaves while standing in releases Guide");
}

} // namespace

int main() try {
    heldTogetherIsGuide();
    shortTogetherOrApartIsNot();
    aPadThatLeavesLetsGo();
    std::puts("guide_stand_in: ok");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
