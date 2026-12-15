#include "monitor.hpp"


#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_video.h>

#include "lucent/log.h"

namespace opensu::session {

std::optional<display::Output> readMonitor() {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland,x11");
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        lucent::error("session", "cannot start SDL video: {}", SDL_GetError());
        return std::nullopt;
    }
    // Gamescope's -W and -H are pixels, which the mode is given in.
    std::optional<display::Output> output = display::displayOutput(SDL_GetPrimaryDisplay());
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    return output;
}

} // namespace opensu::session
