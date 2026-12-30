#include "player_watch.hpp"

#include <array>
#include <cstdlib>
#include <utility>

namespace opensu::stream {
namespace {

/// A quarter of a stick's way, past what a worn one drifts.
constexpr int stickMoved = 8192;
constexpr int triggerMoved = 40;

bool moved(int from, int to, int least) {
    return std::abs(to - from) >= least;
}

bool playedWith(const wire::PadState& from, const wire::PadState& to) {
    const std::array sticks{std::pair{from.leftX, to.leftX}, std::pair{from.leftY, to.leftY},
                            std::pair{from.rightX, to.rightX}, std::pair{from.rightY, to.rightY}};
    for (const auto& [was, now] : sticks) {
        if (moved(was, now, stickMoved)) {
            return true;
        }
    }
    return from.buttons != to.buttons || moved(from.leftTrigger, to.leftTrigger, triggerMoved) ||
           moved(from.rightTrigger, to.rightTrigger, triggerMoved);
}

} // namespace

Idleness idlenessOf(std::chrono::steady_clock::duration quiet,
                    std::chrono::steady_clock::duration limit) {
    if (limit == limit.zero() || quiet < limit - idleWarning) {
        return Idleness::Played;
    }
    return quiet < limit ? Idleness::Warned : Idleness::Over;
}

void PlayerWatch::begin(Clock::time_point now) {
    const std::lock_guard lock{mutex_};
    lastPlayed_ = now;
    warned_ = false;
    answering_ = false;
}

bool PlayerWatch::pad(const wire::PadState& state, Clock::time_point now) {
    const std::lock_guard lock{mutex_};
    if (playedWith(pad_, state)) {
        pad_ = state;
        played(now);
    }
    return passes();
}

bool PlayerWatch::keys(const wire::KeyState& state, Clock::time_point now) {
    const std::lock_guard lock{mutex_};
    if (keys_ != state) {
        keys_ = state;
        played(now);
    }
    return passes();
}

bool PlayerWatch::mouse(const wire::MouseState& state, Clock::time_point now) {
    const std::lock_guard lock{mutex_};
    if (mouse_ != state) {
        mouse_ = state;
        played(now);
    }
    return passes();
}

PlayerWatch::Clock::time_point PlayerWatch::lastPlayed() const {
    const std::lock_guard lock{mutex_};
    return lastPlayed_;
}

void PlayerWatch::warn() {
    const std::lock_guard lock{mutex_};
    warned_ = true;
}

void PlayerWatch::played(Clock::time_point now) {
    lastPlayed_ = now;
    if (std::exchange(warned_, false)) {
        answering_ = true;
    }
}

bool PlayerWatch::passes() {
    answering_ = answering_ && (pad_.buttons != 0 || !keys_.held.empty() || mouse_.buttons != 0);
    return !answering_;
}

} // namespace opensu::stream
