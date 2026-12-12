#include "rumble_relay.hpp"

#include <algorithm>

namespace opensu::stream {

namespace {

bool goesOn(const wire::Rumble& rumble) {
    return rumble.length == 0 && (rumble.strong != 0 || rumble.weak != 0);
}

} // namespace

void RumbleSend::take(const gamepad::Rumble& rumble) {
    const std::uint32_t sequence = current_ ? current_->sequence + 1 : 1;
    current_ = wire::Rumble{
        .sequence = sequence,
        .strong = rumble.strong,
        .weak = rumble.weak,
        .length = rumble.length,
        .count = static_cast<std::uint16_t>(std::clamp(rumble.count, 0, 0xffff)),
    };
    fresh_ = true;
}

std::optional<wire::Rumble> RumbleSend::due(Clock::time_point now) {
    if (!current_) {
        return std::nullopt;
    }
    const bool stops = current_->strong == 0 && current_->weak == 0;
    if (fresh_) {
        fresh_ = false;
        sent_ = now;
        if (stops) {
            stopped_ = now;
        }
        return current_;
    }
    const bool repeats = goesOn(*current_) || (stops && now - stopped_ < stopRepeatsFor);
    if (repeats && now - sent_ >= resendEvery) {
        sent_ = now;
        return current_;
    }
    return std::nullopt;
}

std::optional<gamepad::Rumble> RumbleReplay::heard(const wire::Rumble& heard) {
    const bool repeat = last_ == heard.sequence;
    if (repeat && !goesOn(heard)) {
        return std::nullopt;
    }
    last_ = heard.sequence;
    return gamepad::Rumble{
        .strong = heard.strong,
        .weak = heard.weak,
        .length = goesOn(heard) ? heldFor : heard.length,
        .count = heard.count,
    };
}

} // namespace opensu::stream
