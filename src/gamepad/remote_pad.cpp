#include "remote_pad.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>
#include <vector>

#include <linux/input-event-codes.h>
#include <poll.h>

#include "forward_map.hpp"

namespace opensu::gamepad {

RemotePad::RemotePad(const std::shared_ptr<VirtualPad>& seat, bool lent)
    : pad_{seat ? seat : std::make_shared<VirtualPad>()}, translator_{VirtualPad::capabilities()} {
    if (seat && lent) {
        return;
    }
    answering_ = std::jthread{[this, pad = pad_](const std::stop_token& stop) {
        pollfd asked{.fd = pad->rumbleFd(), .events = POLLIN, .revents = 0};
        while (!stop.stop_requested()) {
            if (::poll(&asked, 1, 100) <= 0) {
                continue;
            }
            if (const std::optional<Rumble> rumble = pad->takeRumble()) {
                const std::lock_guard lock{rumbleMutex_};
                rumble_.push_back(*rumble);
            }
        }
    }};
}

std::vector<Rumble> RemotePad::takeRumble() {
    const std::lock_guard lock{rumbleMutex_};
    return std::exchange(rumble_, {});
}

void RemotePad::setMapping(ForwardMap map, std::chrono::milliseconds holdDelay) {
    translator_.setChords(ChordTriggers{.chords = {}, .holdDelay = holdDelay});
    modifiers_.clear();
    for (const auto& [chord, outputs] : map.chords) {
        modifiers_.insert(chord.modifier);
    }
    translator_.setForwardMap(std::move(map));
}

void RemotePad::follow(const PadSnapshot& pad) {
    const std::function<std::int32_t(Button)> level = [&pad](Button button) -> std::int32_t {
        if (button == Button::L2) {
            return pad.leftTrigger;
        }
        if (button == Button::R2) {
            return pad.rightTrigger;
        }
        return pad.holds(button) ? 1 : 0;
    };
    std::vector<PadEvent> events;
    const auto put = [this, &events](const PadEvent& event) {
        auto& slot = state_[{event.type, event.code}];
        if (slot != event.value) {
            slot = event.value;
            events.push_back(event);
        }
    };
    const auto play = [&put, &level](Button button) {
        if (const std::optional<std::uint16_t> key = ownKey(button)) {
            put(PadEvent{EV_KEY, *key, level(button)});
        } else if (const std::optional<PadEvent> event = virtualPadEvent(button, level)) {
            put(*event);
        }
    };
    // One state can hold a whole chord, which starts with its modifier.
    std::ranges::for_each(modifiers_, play);
    std::ranges::for_each(padButtons, play);
    std::ranges::for_each(backButtons, play);
    const std::array<std::pair<std::uint16_t, std::int32_t>, 4> sticks{{
        {ABS_X, pad.sticks.leftX},
        {ABS_Y, pad.sticks.leftY},
        {ABS_RX, pad.sticks.rightX},
        {ABS_RY, pad.sticks.rightY},
    }};
    for (const auto& [code, value] : sticks) {
        put(PadEvent{EV_ABS, code, value});
    }
    if (events.empty()) {
        return;
    }
    std::vector<PadEvent> forward;
    std::vector<Event> controls;
    const ChordGate::Clock::time_point now = ChordGate::Clock::now();
    for (const PadEvent& event : events) {
        translator_.translate(event, forward, controls, now);
    }
    if (forward.empty()) {
        return;
    }
    if (forward.back().type != EV_SYN) {
        forward.push_back(PadEvent{EV_SYN, SYN_REPORT, 0});
    }
    pad_->write(forward);
}

void RemotePad::move(const Motion& motion) {
    if (VirtualPad::isXbox(pad_->kind())) {
        return;
    }
    motion_ = motion;
    pad_->move(motion);
}

void RemotePad::rest() {
    follow(PadSnapshot{});
    if (motion_ && motion_->gyro != decltype(motion_->gyro){}) {
        // A turn left standing would keep the game's camera turning.
        motion_->gyro = {};
        pad_->move(*motion_);
    }
}

} // namespace opensu::gamepad
