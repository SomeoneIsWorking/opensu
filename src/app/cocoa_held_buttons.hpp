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

    /// The buttons down after `down` of the key that stands in for the right one.
    unsigned rightKey(bool down) noexcept {
        rightKey_ = down;
        return buttons();
    }
    [[nodiscard]] bool rightKeyDown() const noexcept {
        return rightKey_;
    }

    /// The shell has the input, so a release may never come here.
    void clear() noexcept {
        held_ = 0;
        rightKey_ = false;
    }

  private:
    static constexpr unsigned right = 2;
    [[nodiscard]] unsigned buttons() const noexcept {
        return held_ | (rightKey_ ? right : 0U);
    }

    unsigned held_{0};
    bool rightKey_{false};
};

} // namespace opensu::app
