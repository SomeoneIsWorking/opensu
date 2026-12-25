#include "loop_rest.hpp"

#include <algorithm>

#include "lucent/log.h"

namespace opensu::app {

bool LoopRest::follow(bool away, bool busy, std::uint64_t inputs, Clock::time_point now) {
    if (!lastInput_ || inputs != inputs_) {
        inputs_ = inputs;
        lastInput_ = now;
    }
    const bool resting = away && !busy && now - *lastInput_ >= host::dimsAfter;
    if (resting != resting_) {
        resting_ = resting;
        lucent::info("loop", "{}",
                     resting ? "resting: the player is away and nothing runs"
                             : "awake: drawing every frame");
    }
    return resting_;
}

bool LoopRest::draws(std::int64_t minute, std::uint64_t print, bool due) {
    if (resting_ && drawnMinute_ == minute) {
        return false;
    }
    drawnMinute_ = minute;
    return resting_ || due || drawnPrint_ != print;
}

void LoopRest::sleep(const std::function<bool()>& pending) {
    const Clock::time_point until = Clock::now() + restingPass;
    std::unique_lock lock{wakeMutex_};
    while (!woken_ && !pending()) {
        const Clock::time_point now = Clock::now();
        if (now >= until) {
            break;
        }
        woke_.wait_for(lock, std::min<Clock::duration>(until - now, eventPoll));
    }
    woken_ = false;
}

void LoopRest::sleep(const std::function<bool()>& pending, Clock::time_point until,
                     const std::function<std::optional<Clock::time_point>()>& due) {
    std::unique_lock lock{wakeMutex_};
    while (!woken_) {
        pictureCame_ = false;
        // Asked unlocked: the picture's maker must never wait for either to answer.
        lock.unlock();
        const Clock::time_point end =
            pending() ? Clock::time_point{} : std::min(until, due().value_or(until));
        const bool over = Clock::now() >= end;
        lock.lock();
        if (over) {
            break;
        }
        woke_.wait_until(lock, end, [this] {
            return woken_ || pictureCame_;
        });
    }
    woken_ = false;
}

void LoopRest::sleepOverGame(const std::function<bool()>& pending) {
    std::unique_lock lock{wakeMutex_};
    overGame_ = true;
    // Asked unlocked: what it pumps tells `heard`.
    lock.unlock();
    const bool waits = !pending();
    lock.lock();
    if (waits) {
        woke_.wait_for(lock, overGamePass, [this] {
            return woken_;
        });
    }
    overGame_ = false;
    woken_ = false;
}

void LoopRest::heard() {
    if (!overGame_) {
        return;
    }
    wake();
}

void LoopRest::wake() {
    const std::lock_guard lock{wakeMutex_};
    woken_ = true;
    woke_.notify_one();
}

void LoopRest::pictureCame() {
    const std::lock_guard lock{wakeMutex_};
    pictureCame_ = true;
    woke_.notify_one();
}

} // namespace opensu::app
