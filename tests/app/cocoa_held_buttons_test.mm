// That a game gets a trackpad tap, whose press and release are both waiting when the first is
// handled, and that no button stays down for it after a release it never saw.
#include "app/cocoa_held_buttons.hpp"

#include <cstdio>
#include <string_view>

#include "support/test_main.hpp"

namespace {

int failures = 0;

void expect(bool condition, std::string_view what) {
    if (!condition) {
        std::printf("FAILED: %.*s\n", static_cast<int>(what.size()), what.data());
        ++failures;
    }
}

NSEvent* mouse(NSEventType type) {
    return [NSEvent mouseEventWithType:type
                              location:NSZeroPoint
                         modifierFlags:0
                             timestamp:0
                          windowNumber:0
                               context:nil
                           eventNumber:0
                            clickCount:1
                              pressure:0];
}

void aTapIsAClick() {
    opensu::app::CocoaHeldButtons held;
    expect(held.after(mouse(NSEventTypeLeftMouseDown)) == 1, "a tap presses the left button");
    expect(held.after(mouse(NSEventTypeLeftMouseUp)) == 0, "a tap lets go of it");
    expect(held.after(mouse(NSEventTypeRightMouseDown)) == 2, "a two-finger tap presses the right");
    expect(held.after(mouse(NSEventTypeRightMouseUp)) == 0, "and lets go of it");
}

void aDragHolds() {
    opensu::app::CocoaHeldButtons held;
    held.after(mouse(NSEventTypeLeftMouseDown));
    expect(held.after(mouse(NSEventTypeLeftMouseDragged)) == 1, "a drag keeps the button down");
}

void aReleaseTheShellTook() {
    opensu::app::CocoaHeldButtons held;
    held.after(mouse(NSEventTypeLeftMouseDown));
    expect(held.after(mouse(NSEventTypeMouseMoved)) == 0, "a plain move means nothing is down");
}

} // namespace

int main() try {
    @autoreleasepool {
        aTapIsAClick();
        aDragHolds();
        aReleaseTheShellTook();
    }
    return failures == 0 ? 0 : 1;
} catch (...) {
    return opensu::test::escaped();
}
