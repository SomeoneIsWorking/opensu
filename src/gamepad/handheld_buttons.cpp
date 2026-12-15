#include "handheld_buttons.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include <linux/input-event-codes.h>

namespace opensu::gamepad {

namespace {

/// The back buttons' keys and the paddles they are: M1 the left one, L4; M2 the right one, R4.
constexpr std::array<std::pair<std::uint16_t, std::uint16_t>, 2> backButtonKeys{{
    {KEY_F14, BTN_TRIGGER_HAPPY7},
    {KEY_F15, BTN_TRIGGER_HAPPY5},
}};

} // namespace

bool HandheldButtons::carries(std::uint16_t code) noexcept {
    return code == KEY_F16 || code == KEY_PROG1 ||
           std::ranges::any_of(backButtonKeys, [code](const auto& back) {
               return back.first == code;
           });
}

void HandheldButtons::feed(std::uint16_t code, std::int32_t value, Clock::time_point at) {
    if (const auto back = std::ranges::find(backButtonKeys, code,
                                            &std::pair<std::uint16_t, std::uint16_t>::first);
        back != backButtonKeys.end()) {
        // A key held down repeats; the paddle is already down.
        if (value == 0 || value == 1) {
            held_.push_back(PadEvent{EV_KEY, back->second, value});
        }
        return;
    }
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
    for (const PadEvent& back : held_) {
        events.push_back(back);
        events.push_back(PadEvent{EV_SYN, SYN_REPORT, 0});
    }
    held_.clear();
    while (!steps_.empty() && steps_.front().at <= at) {
        events.push_back(steps_.front().event);
        events.push_back(PadEvent{EV_SYN, SYN_REPORT, 0});
        steps_.pop_front();
    }
    return events;
}

std::optional<HandheldButtons::Clock::time_point> HandheldButtons::next() const {
    if (!held_.empty()) {
        return Clock::time_point::min();
    }
    if (steps_.empty()) {
        return std::nullopt;
    }
    return steps_.front().at;
}

} // namespace opensu::gamepad
