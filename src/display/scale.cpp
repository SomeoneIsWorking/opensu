#include "scale.hpp"

#include <algorithm>

#include "lucent/log.h"
#include "panel.hpp"
#include "recommended_scale.hpp"

namespace opensu::display {

namespace {

/// In pixels; the display's rather than the window's, so a split screen keeps the size of things.
int displayShortSide(SDL_Window* window) {
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    if (mode == nullptr) {
        return 0;
    }
    const float density = mode->pixel_density > 0.0F ? mode->pixel_density : 1.0F;
    return static_cast<int>(static_cast<float>(std::min(mode->w, mode->h)) * density);
}

} // namespace

float DisplayScale::of(SDL_Window* window, Size pixels) {
    // The window system's scale follows the window from screen to screen; a recommended one only
    // changes with the screen or its size.
    if (!source_.stated && source_.unscaled && decided_ > 0.0F &&
        pixels.width == decidedFor_.width && pixels.height == decidedFor_.height) {
        return decided_;
    }
    const float scale = decide(window, pixels);
    if (scale != decided_) {
        decided_ = scale;
        lucent::info("display", "{} pixels per dp on {}x{}: {}", scale, pixels.width, pixels.height,
                     source_.stated     ? "stated"
                     : source_.unscaled ? "recommended"
                                        : "the window system's");
    }
    decidedFor_ = pixels;
    return decided_;
}

float DisplayScale::decide(SDL_Window* window, Size pixels) const {
    if (source_.stated) {
        return *source_.stated;
    }
    if (source_.unscaled) {
        const Panel panel = source_.connector ? shownScreen().value_or(DrmScreen{}).panel : Panel{};
        lucent::info("display", "screen of {}x{}, glass {}x{} mm{}", pixels.width, pixels.height,
                     panel.widthMm, panel.heightMm, panel.builtIn ? ", built in" : "");
        return recommendedScale(pixels, panel);
    }
    const float scale = SDL_GetWindowDisplayScale(window);
    return roomyScale(scale > 0.0F ? scale : 1.0F, displayShortSide(window),
                      source_.leastShortSideDp);
}

} // namespace opensu::display
