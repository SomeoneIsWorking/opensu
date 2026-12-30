// That the loop's wait over a macOS game has each event taken as it comes, not when the wait ends.
// The events are posted to this process's own queue.
#import <AppKit/AppKit.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string_view>
#include <thread>
#include <vector>

#include "app/cocoa_input_wait.hpp"
#include "support/test_main.hpp"

namespace {

using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

int failures = 0;

void expect(bool condition, std::string_view what) {
    if (!condition) {
        std::printf("FAILED: %.*s\n", static_cast<int>(what.size()), what.data());
        ++failures;
    }
}

void post(NSInteger number) {
    @autoreleasepool {
        [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined
                                            location:NSZeroPoint
                                       modifierFlags:0
                                           timestamp:0
                                        windowNumber:0
                                             context:nil
                                             subtype:0
                                               data1:number
                                               data2:0]
                 atStart:NO];
    }
}

/// Takes what waits, keeping when each numbered event was taken; `own` ends the wait.
bool take(std::vector<Clock::time_point>& taken, NSInteger own) {
    bool ends = false;
    while (NSEvent* event = [NSApp nextEventMatchingMask:NSEventMaskAny
                                               untilDate:NSDate.distantPast
                                                  inMode:NSDefaultRunLoopMode
                                                 dequeue:YES]) {
        if (event.type == NSEventTypeApplicationDefined && event.subtype == 0) {
            taken.push_back(Clock::now());
            ends = ends || event.data1 == own;
        }
    }
    return ends;
}

/// A game's events are each taken as they come and end nothing; the shell's own, posted last, does.
void takesEachEventAsItComes() {
    constexpr int moves = 30;
    constexpr NSInteger own = -1;
    std::vector<Clock::time_point> posted;
    std::vector<Clock::time_point> taken;
    posted.reserve(moves + 1);
    const Clock::time_point began = Clock::now();
    {
        std::jthread hand{[&] {
            for (int i = 0; i <= moves; ++i) {
                std::this_thread::sleep_for(milliseconds{8});
                posted.push_back(Clock::now());
                post(i < moves ? i : own);
            }
        }};
        opensu::app::awaitCocoaInput(began + std::chrono::seconds{20}, [&] {
            return take(taken, own);
        });
    }
    expect(Clock::now() - began < std::chrono::seconds{20}, "an event of the shell's ends the wait");
    expect(taken.size() == posted.size(), "a game's events do not end the wait");
    std::vector<Clock::duration> late;
    for (std::size_t i = 0; i < std::min(taken.size(), posted.size()); ++i) {
        late.push_back(taken[i] - posted[i]);
    }
    std::ranges::sort(late);
    expect(!late.empty() && late[late.size() / 2] < milliseconds{2},
           "an event is taken as it comes");
}

} // namespace

int main() try {
    [NSApplication sharedApplication];
    takesEachEventAsItComes();
    return failures == 0 ? 0 : 1;
} catch (...) {
    return opensu::test::escaped();
}
