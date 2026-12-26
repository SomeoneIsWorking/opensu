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

void takesEachEventAsItComes() {
    constexpr int moves = 30;
    std::vector<Clock::time_point> posted;
    std::vector<Clock::time_point> taken;
    posted.reserve(moves);
    const Clock::time_point began = Clock::now();
    {
        std::jthread hand{[&] {
            for (int i = 0; i < moves; ++i) {
                std::this_thread::sleep_for(milliseconds{8});
                posted.push_back(Clock::now());
                post(i);
            }
        }};
        opensu::app::awaitCocoaInput(began + milliseconds{600}, [&] {
            return take(taken, -1);
        });
    }
    expect(Clock::now() - began >= milliseconds{600}, "a game's events do not end the wait");
    expect(taken.size() == posted.size(), "every event was taken");
    std::vector<Clock::duration> late;
    for (std::size_t i = 0; i < std::min(taken.size(), posted.size()); ++i) {
        late.push_back(taken[i] - posted[i]);
    }
    std::ranges::sort(late);
    expect(!late.empty() && late[late.size() / 2] < milliseconds{2},
           "an event is taken as it comes");
}

void endsForTheShellsOwn() {
    std::vector<Clock::time_point> taken;
    const Clock::time_point began = Clock::now();
    std::jthread hand{[] {
        std::this_thread::sleep_for(milliseconds{20});
        post(7);
    }};
    opensu::app::awaitCocoaInput(began + std::chrono::seconds{5}, [&] {
        return take(taken, 7);
    });
    expect(Clock::now() - began < std::chrono::seconds{2}, "an event of the shell's ends the wait");
}

} // namespace

int main() try {
    [NSApplication sharedApplication];
    takesEachEventAsItComes();
    endsForTheShellsOwn();
    return failures == 0 ? 0 : 1;
} catch (...) {
    return opensu::test::escaped();
}
