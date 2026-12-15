#include "output.hpp"

#include <cmath>
#include <mutex>
#include <string>

#include <SDL3/SDL_video.h>

#include "lucent/log.h"

namespace opensu::display {
namespace {

/// The shell asks for its window's display every frame: a display that stops answering is said
/// once, not at every frame, and said again only once it answers.
class Unanswered {
  public:
    void failed(std::uint32_t display, const std::string& why) {
        const std::lock_guard lock{mutex_};
        if (failing_ && display_ == display && why_ == why) {
            return;
        }
        failing_ = true;
        display_ = display;
        why_ = why;
        lucent::warn("session", "no display mode for display {}: {}", display, why);
    }

    void answered(std::uint32_t display) {
        const std::lock_guard lock{mutex_};
        if (!failing_ || display_ != display) {
            return;
        }
        failing_ = false;
        lucent::info("session", "display {} gives its mode again", display);
    }

  private:
    std::mutex mutex_;
    bool failing_{false};
    std::uint32_t display_{0};
    std::string why_;
};

Unanswered unanswered;

} // namespace

std::optional<Output> displayOutput(std::uint32_t display) {
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(display);
    if (mode == nullptr || mode->w <= 0 || mode->h <= 0) {
        unanswered.failed(display, SDL_GetError());
        return std::nullopt;
    }
    unanswered.answered(display);
    // A scaled Wayland desktop gives its modes in its own units: 3840x2160 at 250% is 1536x864.
    const float density = mode->pixel_density > 0.0F ? mode->pixel_density : 1.0F;
    return Output{.width = static_cast<int>(std::lround(static_cast<float>(mode->w) * density)),
                  .height = static_cast<int>(std::lround(static_cast<float>(mode->h) * density)),
                  .refreshHz = static_cast<int>(std::lround(mode->refresh_rate))};
}

} // namespace opensu::display
