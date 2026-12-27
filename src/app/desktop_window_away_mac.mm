#import <AppKit/AppKit.h>

#include "desktop_window_away.hpp"

namespace opensu::app {

bool desktopBringsWindowBack() noexcept {
    return true;
}

void putDesktopWindowAway(SDL_Window* /*window*/, bool away) {
    if (away) {
        [NSApp hide:nil];
    } else {
        [NSApp unhide:nil];
    }
}

} // namespace opensu::app
