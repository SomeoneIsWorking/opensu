#include "desktop_window_away.hpp"

#include <SDL3/SDL_video.h>

namespace opensu::app {

bool desktopBringsWindowBack() noexcept {
    return false;
}

void putDesktopWindowAway(SDL_Window* window, bool away) {
    if (away) {
        SDL_HideWindow(window);
    } else {
        SDL_ShowWindow(window);
        SDL_RaiseWindow(window);
    }
}

} // namespace opensu::app
