#include "no_graphics.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_messagebox.h>

#include "lucent/log.h"

namespace opensu::app {

void sayNoGraphics(const std::string& reason) {
    const std::string words =
        OPENSU_DISPLAY_NAME " could not start this computer's graphics: " + reason;
    if (!SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, OPENSU_DISPLAY_NAME, words.c_str(),
                                  nullptr)) {
        lucent::warn("shell", "no message box: {}", SDL_GetError());
    }
}

} // namespace opensu::app
