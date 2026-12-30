// cocoa_held_buttons — which mouse buttons a macOS game is told are down, read from the events
// themselves. A trackpad tap's press and release arrive together, so the buttons the system says
// are down when the press is handled are none.
#pragma once

#ifndef __OBJC__
#error "cocoa_held_buttons.hpp is for Objective-C++"
#endif
#import <AppKit/AppKit.h>

namespace opensu::app {

/// Takes the game's mouse events in order. Bits as the embed socket's: left 1, right 2, middle 4.
class CocoaHeldButtons {
  public:
    /// The buttons down after `event`.
    unsigned after(NSEvent* event);

    /// The shell has the input, so a release may never come here.
    void clear() noexcept {
        held_ = 0;
    }

  private:
    unsigned held_{0};
};

} // namespace opensu::app
