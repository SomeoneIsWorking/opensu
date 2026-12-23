#include "brightness_control.hpp"

#include <algorithm>

namespace opensu::app {

BrightnessControl::BrightnessControl(host::Backlight* backlight) : backlight_{backlight} {
    refresh();
}

void BrightnessControl::refresh() {
    level_.set(backlight_ != nullptr ? backlight_->percent() : std::nullopt);
}

void BrightnessControl::poll(std::chrono::steady_clock::time_point now) {
    if (now - lastRead_ >= brightnessPollInterval) {
        lastRead_ = now;
        refresh();
    }
}

std::string BrightnessControl::set(int percent) {
    if (backlight_ == nullptr) {
        return "no display brightness control";
    }
    // Fully dark leaves nothing to find the control by.
    std::string refused = backlight_->setPercent(std::clamp(percent, 1, 100));
    refresh();
    return refused;
}

std::string BrightnessControl::step(int delta) {
    refresh();
    const std::optional<int> now = percent();
    return now ? set(*now + delta) : "the brightness cannot be read";
}

} // namespace opensu::app
