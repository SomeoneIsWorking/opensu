#include "loop_rest.hpp"

#include <algorithm>

#include "lucent/log.h"

namespace opensu::app {

bool LoopRest::follow(bool away, bool busy, std::uint64_t inputs, Clock::time_point now) {
    if (!lastInput_ || inputs != inputs_) {
        inputs_ = inputs;
        lastInput_ = now;
    }
    busy_ = busy;
    const bool resting = away && !busy && now - *lastInput_ >= host::dimsAfter;
    if (resting != resting_) {
        resting_ = resting;
        lucent::info("loop", "{}",
                     resting ? "resting: the player is away and nothing runs"
                             : "awake: drawing every frame");
    }
    return resting_;
}

bool LoopRest::draws(std::int64_t minute, std::uint64_t print, Clock::time_point now) {
    if (lastPrint_ != print) {
        lastPrint_ = print;
        changedAt_ = now;
    }
    if (resting_ && drawnMinute_ == minute) {
        return false;
    }
    drawnMinute_ = minute;
    return resting_ || drawnPrint_ != print;
}

LoopRest::Clock::duration LoopRest::pause(Clock::duration frame, Clock::time_point now,
                                          bool unreported) const {
    if (!unreported || busy_ || now - changedAt_ < stillAfter) {
        return frame;
    }
    // STOPGAP: every screen says when what it shows changed (`gpu2d::ui::Screen::revision`), so
    // none is laid out while still, because until then only laying such a screen out finds it.
    return std::max<Clock::duration>(frame, stillPass);
}

void LoopRest::sleep(const std::function<bool()>& pending) {
    sleep(pending, restingPass, eventPoll);
}

void LoopRest::sleep(const std::function<bool()>& pending, Clock::duration longest,
                     Clock::duration poll) {
    const Clock::time_point until = Clock::now() + longest;
    std::unique_lock lock{wakeMutex_};
    while (!woken_ && !pending()) {
        const Clock::time_point now = Clock::now();
        if (now >= until) {
            break;
        }
        woke_.wait_for(lock, std::min<Clock::duration>(until - now, poll));
    }
    woken_ = false;
}

void LoopRest::wake() {
    const std::lock_guard lock{wakeMutex_};
    woken_ = true;
    woke_.notify_one();
}

} // namespace opensu::app
