#include "handheld_buttons.hpp"

#include <algorithm>

#include <linux/input-event-codes.h>

namespace opensu::gamepad {

bool HandheldButtons::carries(std::uint16_t code) noexcept {
    return code == KEY_F16 || code == KEY_PROG1;
}

void HandheldButtons::feed(std::uint16_t code, std::int32_t value, Clock::time_point at) {
    if (!carries(code) || value != 1) {
        return;
    }
    Clock::time_point when = steps_.empty() ? at : std::max(at, steps_.back().at + handheldStep);
    const auto step = [this, &when](std::uint16_t key, std::int32_t pressed) {
        steps_.push_back(Step{when, PadEvent{EV_KEY, key, pressed}});
        when += handheldStep;
    };
    step(BTN_MODE, 1);
    if (code == KEY_PROG1) {
        step(BTN_SOUTH, 1);
        step(BTN_SOUTH, 0);
    }
    step(BTN_MODE, 0);
}

std::vector<PadEvent> HandheldButtons::due(Clock::time_point at) {
    std::vector<PadEvent> events;
    while (!steps_.empty() && steps_.front().at <= at) {
        events.push_back(steps_.front().event);
        events.push_back(PadEvent{EV_SYN, SYN_REPORT, 0});
        steps_.pop_front();
    }
    return events;
}

std::optional<HandheldButtons::Clock::time_point> HandheldButtons::next() const {
    if (steps_.empty()) {
        return std::nullopt;
    }
    return steps_.front().at;
}

} // namespace opensu::gamepad
