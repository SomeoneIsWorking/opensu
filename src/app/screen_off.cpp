#include "screen_off.hpp"

#include "lucent/log.h"

namespace opensu::app {

ScreenOff::ScreenOff(std::unique_ptr<ScreenPower> screen, std::function<void(bool off)> lights)
    : screen_{std::move(screen)}, lights_{std::move(lights)} {
    if (screen_ && !screen_->set(true)) {
        lucent::warn("screen", "the screen could not be asked to be on");
    }
}

ScreenOff::~ScreenOff() {
    turnOn(Clock::now());
}

bool ScreenOff::darken(Clock::time_point now, bool picked) {
    if (!screen_) {
        return false;
    }
    if (!screen_->set(false)) {
        lucent::warn("screen", "the screen could not be turned off");
        return false;
    }
    off_ = true;
    picked_ = picked;
    turnedOff_ = now;
    waking_.reset();
    waker_.reset();
    lights_(true);
    lucent::info("screen", "the screen is off: {}",
                 picked ? "picked" : "nobody touches the machine");
    return true;
}

bool ScreenOff::turnOff(Clock::time_point now) {
    return off_ || darken(now, true);
}

void ScreenOff::turnOn(Clock::time_point now) {
    if (!off_) {
        return;
    }
    lastTouch_ = now;
    // Still off: the next touch tries again.
    if (!screen_->set(true)) {
        lucent::warn("screen", "the screen could not be turned on");
        return;
    }
    off_ = false;
    lights_(false);
    lucent::info("screen", "the screen is on");
}

bool ScreenOff::notePads(std::span<const gamepad::Event> pads) {
    using Kind = gamepad::Event::Kind;
    bool touched = false;
    for (const gamepad::Event& event : pads) {
        if (event.kind == Kind::Disconnected) {
            std::erase_if(padsHeld_, [&event](const auto& held) {
                return held.first == event.source;
            });
            continue;
        }
        touched = touched || event.kind == Kind::Connected || event.pressed;
        if (event.kind == Kind::Button && event.pressed) {
            padsHeld_.emplace(event.source, event.button);
        } else if (event.kind == Kind::Button) {
            padsHeld_.erase({event.source, event.button});
        }
    }
    return touched;
}

void ScreenOff::followWaker(bool held, Clock::time_point now) {
    if (!waker_) {
        return;
    }
    waker_->down = waker_->down && held;
    if (waker_->down) {
        waker_->last = now;
    } else if (now - waker_->last >= powerButtonSettle) {
        waker_.reset();
    }
}

bool ScreenOff::follow(const Pass& pass, Clock::time_point now) {
    const bool woke = pass.wakes != wakes_;
    wakes_ = pass.wakes;
    const bool touched = notePads(pass.pads) || pass.touched || woke;
    if (!screen_) {
        return true;
    }
    if (off_) {
        const bool lettingGo = !woke && now - turnedOff_ < settle;
        // A game that starts is shown, unless the player picked the dark.
        if ((touched && !lettingGo) || (pass.busy && !picked_)) {
            turnOn(now);
            waking_ = now;
            if (!off_) {
                waker_ = Waker{.last = now};
            }
        }
        ++kept_;
        return false;
    }
    const bool held = pass.held || !padsHeld_.empty();
    followWaker(held, now);
    if (touched || pass.busy || !lastTouch_) {
        lastTouch_ = now;
    }
    if (waking_) {
        if (held && now - *waking_ < letGo) {
            ++kept_;
            return false;
        }
        waking_.reset();
    }
    if (pass.after > pass.after.zero() && now - *lastTouch_ >= pass.after) {
        lastTouch_ = now;
        static_cast<void>(darken(now, false));
    }
    return true;
}

} // namespace opensu::app
