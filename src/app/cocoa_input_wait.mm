#import <AppKit/AppKit.h>

#include "cocoa_input_wait.hpp"

namespace opensu::app {

void awaitCocoaInput(std::chrono::steady_clock::time_point until,
                     const std::function<bool()>& take) {
    while (!take()) {
        const std::chrono::duration<double> left = until - std::chrono::steady_clock::now();
        if (left.count() <= 0) {
            return;
        }
        @autoreleasepool {
            // Left in the queue: `take` takes it the way the loop always does.
            [NSApp nextEventMatchingMask:NSEventMaskAny
                               untilDate:[NSDate dateWithTimeIntervalSinceNow:left.count()]
                                  inMode:NSDefaultRunLoopMode
                                 dequeue:NO];
        }
    }
}

} // namespace opensu::app
