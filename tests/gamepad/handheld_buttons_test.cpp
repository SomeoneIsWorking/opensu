// A handheld's buttons beside the screen as taps on its pad: the left one Guide, the right one
// Guide + A, each step 80 ms after the last.
#include "handheld_buttons.hpp"

#include <cstdio>

#include <linux/input-event-codes.h>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::gamepad::HandheldButtons;
using opensu::gamepad::handheldStep;
using opensu::gamepad::PadEvent;
using opensu::test::expect;
using Clock = HandheldButtons::Clock;
using Events = std::vector<PadEvent>;

constexpr Clock::time_point start{};
constexpr PadEvent report{EV_SYN, SYN_REPORT, 0};

void theLeftButtonIsAGuideTap() {
    HandheldButtons buttons;
    buttons.feed(KEY_F16, 1, start);
    expect(buttons.next() == start, "the tap starts at the press");
    expect(buttons.due(start) == Events{{EV_KEY, BTN_MODE, 1}, report}, "Guide goes down");
    expect(buttons.due(start + handheldStep - std::chrono::milliseconds{1}).empty(),
           "and stays down for a step");
    expect(buttons.due(start + handheldStep) == Events{{EV_KEY, BTN_MODE, 0}, report},
           "then comes up");
    expect(!buttons.next(), "nothing is left");
}

void theRightButtonIsGuideAndA() {
    HandheldButtons buttons;
    buttons.feed(KEY_PROG1, 1, start);
    expect(buttons.due(start + 3 * handheldStep) == Events{{EV_KEY, BTN_MODE, 1},
                                                           report,
                                                           {EV_KEY, BTN_SOUTH, 1},
                                                           report,
                                                           {EV_KEY, BTN_SOUTH, 0},
                                                           report,
                                                           {EV_KEY, BTN_MODE, 0},
                                                           report},
           "Guide down, A tapped under it, Guide up, a step apart");
}

void aPressDuringATapFollowsIt() {
    HandheldButtons buttons;
    buttons.feed(KEY_F16, 1, start);
    buttons.feed(KEY_F16, 0, start + std::chrono::milliseconds{10});
    buttons.feed(KEY_F16, 1, start + std::chrono::milliseconds{20});
    static_cast<void>(buttons.due(start + handheldStep));
    expect(buttons.next() == start + 2 * handheldStep,
           "a second press waits for the first tap's end; a release plays nothing");
}

void otherKeysAreNotTheButtons() {
    HandheldButtons buttons;
    buttons.feed(KEY_F17, 1, start);
    expect(!HandheldButtons::carries(KEY_F17) && !buttons.next(),
           "the right button's long press plays nothing");
}

} // namespace

int main() try {
    theLeftButtonIsAGuideTap();
    theRightButtonIsGuideAndA();
    aPressDuringATapFollowsIt();
    otherKeysAreNotTheButtons();
    std::printf("handheld_buttons: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
