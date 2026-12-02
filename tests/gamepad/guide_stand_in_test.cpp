// Start and Select held together stand in for Guide: let go after the hold, a Guide tap; another
// press during it, Guide pressed first and released when either is let go.
#include "guide_stand_in.hpp"

#include <algorithm>
#include <cstdio>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using paintedwall::gamepad::Button;
using paintedwall::gamepad::Event;
using paintedwall::gamepad::GuideStandIn;
using paintedwall::gamepad::guideStandInHold;
using paintedwall::test::expect;
using Clock = GuideStandIn::Clock;
using std::chrono::milliseconds;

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

void heldThenLetGoIsAGuideTap() {
    GuideStandIn standIn;
    const Clock::time_point t0{};
    std::vector<Event> out = standIn.feed({edge(Button::Start, true)}, t0);
    expect(out.size() == 1 && guides(out, true) == 0, "Start alone passes and is not Guide");
    out = standIn.feed({edge(Button::Select, true)}, t0 + milliseconds{50});
    expect(out.size() == 1 && guides(out, true) == 0, "Select passes; the hold has only begun");
    out = standIn.feed({edge(Button::Select, false)}, t0 + std::chrono::seconds{5});
    expect(out.size() == 3 && out[0].button == Button::Select && guides(out, true) == 1 &&
               guides(out, false) == 1 && out[1].pressed && out[1].source == "pad1",
           "letting go after the hold is a Guide tap after Select's release, however long held");
    out = standIn.feed({edge(Button::Start, false)}, t0 + std::chrono::seconds{6});
    expect(out.size() == 1 && guides(out, true) == 0, "Start's release is Guide no more");
}

void aPressDuringTheHoldPressesGuideFirst() {
    GuideStandIn standIn;
    const Clock::time_point t0{};
    static_cast<void>(standIn.feed({edge(Button::Start, true), edge(Button::Select, true)}, t0));
    std::vector<Event> out = standIn.feed({edge(Button::Y, true)}, t0 + guideStandInHold);
    expect(out.size() == 2 && out[0].button == Button::Guide && out[0].pressed &&
               out[1].button == Button::Y,
           "a press after the hold has Guide pressed before it, as Guide + Y");
    out = standIn.feed({edge(Button::Y, false), edge(Button::X, true)}, t0 + guideStandInHold * 2);
    expect(guides(out, true) == 0 && out.size() == 2, "Guide is pressed once");
    out = standIn.feed({edge(Button::Start, false)}, t0 + guideStandInHold * 3);
    expect(out.size() == 2 && guides(out, false) == 1 && out[1].button == Button::Guide,
           "letting go releases Guide, and no tap follows");
}

void shortTogetherOrApartIsNot() {
    GuideStandIn standIn;
    const Clock::time_point t0{};
    std::vector<Event> out =
        standIn.feed({edge(Button::Start, true), edge(Button::Select, true)}, t0);
    out = standIn.feed({edge(Button::Y, true), edge(Button::Y, false)}, t0 + guideStandInHold / 2);
    expect(guides(out, true) == 0, "a press before the hold is reached is no Guide");
    out = standIn.feed({edge(Button::Select, false)}, t0 + guideStandInHold / 2);
    expect(guides(out, true) == 0, "a short press of both is no Guide");
    out = standIn.feed({edge(Button::Select, true, "pad2")}, t0 + guideStandInHold * 3);
    out = standIn.feed({edge(Button::Start, false)}, t0 + guideStandInHold * 5);
    expect(guides(out, true) == 0, "Start on one pad and Select on another are no Guide");
}

void aPadThatLeavesLetsGo() {
    GuideStandIn standIn;
    const Clock::time_point t0{};
    static_cast<void>(standIn.feed({edge(Button::Start, true), edge(Button::Select, true)}, t0));
    static_cast<void>(standIn.feed({edge(Button::A, true)}, t0 + guideStandInHold));
    const std::vector<Event> out =
        standIn.feed({Event{.kind = Event::Kind::Disconnected, .device = "pad", .source = "pad1"}},
                     t0 + guideStandInHold * 2);
    expect(guides(out, false) == 1 && out.size() == 2,
           "a pad that leaves while Guide is down releases it");
}

} // namespace

int main() try {
    heldThenLetGoIsAGuideTap();
    aPressDuringTheHoldPressesGuideFirst();
    shortTogetherOrApartIsNot();
    aPadThatLeavesLetsGo();
    std::puts("guide_stand_in: ok");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
