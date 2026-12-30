#include "cocoa_held_buttons.hpp"

namespace opensu::app {

unsigned CocoaHeldButtons::after(NSEvent* event) {
    constexpr unsigned left = 1;
    constexpr unsigned right = 2;
    constexpr unsigned middle = 4;
    switch (event.type) {
    case NSEventTypeLeftMouseDown:
        held_ |= left;
        break;
    case NSEventTypeLeftMouseUp:
        held_ &= ~left;
        break;
    case NSEventTypeRightMouseDown:
        held_ |= right;
        break;
    case NSEventTypeRightMouseUp:
        held_ &= ~right;
        break;
    case NSEventTypeOtherMouseDown:
        held_ |= event.buttonNumber == 2 ? middle : 0U;
        break;
    case NSEventTypeOtherMouseUp:
        held_ &= event.buttonNumber == 2 ? ~middle : ~0U;
        break;
    case NSEventTypeMouseMoved:
        // A move with a button down is a drag.
        held_ = 0;
        break;
    default:
        break;
    }
    return held_;
}

} // namespace opensu::app
