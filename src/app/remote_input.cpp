#include "remote_input.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace opensu::app {
namespace {

using gamepad::Button;

std::uint32_t bit(Button button) {
    return 1U << static_cast<unsigned>(button);
}

/// A full trigger, and a stick at the end of its travel, on the virtual pad's scales.
constexpr std::uint8_t fullTrigger = 255;
constexpr std::int16_t fullTravel = 32767;
constexpr double pointerScale = 65535.0;

std::int16_t narrowed(std::int32_t value) {
    return static_cast<std::int16_t>(std::clamp(value, -32768, 32767));
}

std::uint8_t travel(std::int32_t value) {
    return static_cast<std::uint8_t>(std::clamp<std::int32_t>(value, 0, fullTrigger));
}

/// The pointer buttons `frame` saw go down, bit 0 left, 1 middle, 2 right.
std::uint8_t clicks(const PointerFrame& frame) {
    return static_cast<std::uint8_t>((frame.left ? 1U : 0U) | (frame.middle ? 2U : 0U) |
                                     (frame.right ? 4U : 0U));
}

/// The place `share` (0 to 1) of the picture's side, as the host reads it.
std::uint16_t placeAt(double share) {
    return static_cast<std::uint16_t>(std::lround(std::clamp(share, 0.0, 1.0) * pointerScale));
}

/// `button`'s bit in the mouse's state.
std::uint8_t bit(input::MouseButton button) {
    switch (button) {
    case input::MouseButton::Middle:
        return 2;
    case input::MouseButton::Right:
        return 4;
    case input::MouseButton::Left:
    case input::MouseButton::WheelUp:
    case input::MouseButton::WheelDown:
        break;
    }
    return 1;
}

} // namespace

void RemoteInput::button(const gamepad::Event& event) {
    if (event.kind != gamepad::Event::Kind::Button || event.button == Button::Guide ||
        event.button == Button::None || event.button == Button::Search) {
        return;
    }
    if (event.stick) {
        stickHeld_ =
            event.pressed ? stickHeld_ | bit(event.button) : stickHeld_ & ~bit(event.button);
        return;
    }
    if (event.pressed) {
        held_ |= bit(event.button);
        pressedThisFrame_ |= bit(event.button);
        return;
    }
    held_ &= ~bit(event.button);
    if ((pressedThisFrame_ & bit(event.button)) != 0) {
        endedThisFrame_ |= bit(event.button);
    }
}

void RemoteInput::chords(const std::vector<gamepad::Event>& events,
                         const std::vector<gamepad::Chord>& kept) {
    constexpr auto starters = [](Button button) {
        return button == Button::Guide || button == Button::QuickMenu;
    };
    for (const gamepad::Event& event : events) {
        if (event.kind != gamepad::Event::Kind::Button || event.stick) {
            continue;
        }
        const std::uint32_t own = bit(event.button);
        if (!event.pressed) {
            down_ &= ~own;
            chorded_ &= ~own;
            continue;
        }
        down_ |= own;
        if (starters(event.button)) {
            chorded_ |= own;
        }
        for (const gamepad::Chord& chord : kept) {
            if (chord.trigger == event.button && (down_ & bit(chord.modifier)) != 0) {
                chorded_ |= own | bit(chord.modifier);
            }
        }
        chordedThisFrame_ |= chorded_;
    }
}

void RemoteInput::axes(const std::map<std::string, gamepad::PadAxes>& axes) {
    axes_ = axes.empty() ? std::nullopt : std::optional{axes.begin()->second};
    axesPad_ = axes.empty() ? std::string{} : axes.begin()->first;
}

void RemoteInput::motions(const std::map<std::string, gamepad::Motion>& motions) {
    const auto found = motions.find(axesPad_);
    if (axesPad_.empty() || found == motions.end()) {
        still();
        return;
    }
    const gamepad::Motion& motion = found->second;
    motion_ =
        stream::wire::PadMotion{.gyro = motion.gyro,
                                .accel = motion.accel,
                                .timestampUs = static_cast<std::uint32_t>(motion.timestampUs)};
}

bool RemoteInput::moves(const std::map<std::string, gamepad::PadAxes>& axes,
                        const std::map<std::string, gamepad::Motion>& motions) {
    return !axes.empty() && motions.contains(axes.begin()->first);
}

void RemoteInput::still() {
    if (motion_) {
        motion_->gyro = {};
    }
}

void RemoteInput::touchSticks(const gamepad::Sticks& sticks) {
    touchSticks_ = sticks;
}

void RemoteInput::touchMouse(std::uint8_t buttons, std::pair<float, float> lookDp) {
    touchButtons_ = buttons;
    move(lookDp.first * touch::lookCountsPerDp, lookDp.second * touch::lookCountsPerDp);
}

void RemoteInput::move(float acrossCounts, float downCounts) {
    moveRest_.first += acrossCounts;
    moveRest_.second += downCounts;
    const float across = std::trunc(moveRest_.first);
    const float down = std::trunc(moveRest_.second);
    mouse_.moveX += static_cast<std::int32_t>(across);
    mouse_.moveY += static_cast<std::int32_t>(down);
    moveRest_.first -= across;
    moveRest_.second -= down;
}

void RemoteInput::nudge(int dx, int dy) {
    mouse_.moveX += dx;
    mouse_.moveY += dy;
}

void RemoteInput::point(double x, double y) {
    mouse_.x = placeAt(x);
    mouse_.y = placeAt(y);
}

void RemoteInput::press(input::MouseButton button, bool down) {
    const unsigned held = padButtons_;
    padButtons_ =
        static_cast<std::uint8_t>(down ? held | bit(button) : held & ~unsigned{bit(button)});
}

void RemoteInput::turn(int notches) {
    mouse_.wheel += notches;
}

void RemoteInput::pointer(const PointerFrame& frame, const display::Placed& picture, bool held) {
    if (held) {
        move(frame.counts.x, frame.counts.y);
    } else if (frame.point && picture.width > 1 && picture.height > 1 &&
               (!pointed_ || pointed_->x != frame.point->x || pointed_->y != frame.point->y)) {
        pointed_ = frame.point;
        point((static_cast<double>(frame.point->x) - picture.x) / (picture.width - 1),
              (static_cast<double>(frame.point->y) - picture.y) / (picture.height - 1));
    }
    mouse_.buttons = frame.held;
    clicked_ = static_cast<std::uint8_t>(clicked_ | clicks(frame));
    wheelRest_ += frame.wheel;
    const float notches = std::trunc(wheelRest_);
    mouse_.wheel += static_cast<std::int32_t>(notches);
    wheelRest_ -= notches;
}

RemoteInput::State RemoteInput::take() {
    State state;
    state.pad.buttons = held_ | endedThisFrame_ | chorded_ | chordedThisFrame_;
    if (axes_) {
        state.pad.leftX = narrowed(axes_->sticks.leftX);
        state.pad.leftY = narrowed(axes_->sticks.leftY);
        state.pad.rightX = narrowed(axes_->sticks.rightX);
        state.pad.rightY = narrowed(axes_->sticks.rightY);
        state.pad.leftTrigger = travel(axes_->leftTrigger);
        state.pad.rightTrigger = travel(axes_->rightTrigger);
    } else {
        const auto stick = [this](Button less, Button more) {
            const int value =
                ((stickHeld_ & bit(more)) != 0 ? 1 : 0) - ((stickHeld_ & bit(less)) != 0 ? 1 : 0);
            return static_cast<std::int16_t>(value * fullTravel);
        };
        state.pad.leftX = stick(Button::Left, Button::Right);
        state.pad.leftY = stick(Button::Up, Button::Down);
        state.pad.leftTrigger = (state.pad.buttons & bit(Button::L2)) != 0 ? fullTrigger : 0;
        state.pad.rightTrigger = (state.pad.buttons & bit(Button::R2)) != 0 ? fullTrigger : 0;
    }
    if (touchSticks_ != gamepad::Sticks{}) {
        state.pad.leftX = narrowed(touchSticks_.leftX);
        state.pad.leftY = narrowed(touchSticks_.leftY);
        state.pad.rightX = narrowed(touchSticks_.rightX);
        state.pad.rightY = narrowed(touchSticks_.rightY);
    }
    state.motion = motion_;
    state.mouse = mouse_;
    state.mouse.buttons =
        static_cast<std::uint8_t>(unsigned{mouse_.buttons} | unsigned{clicked_} |
                                  unsigned{touchButtons_} | unsigned{padButtons_});
    state.keys.held.assign(keysSent_.begin(),
                           keysSent_.begin() + static_cast<std::ptrdiff_t>(std::min(
                                                   keysSent_.size(), stream::wire::heldKeys)));
    pressedThisFrame_ = 0;
    endedThisFrame_ = 0;
    chordedThisFrame_ = 0;
    clicked_ = 0;
    return state;
}

void RemoteInput::keys(const std::vector<std::uint8_t>& held) {
    std::erase_if(keysKept_, [&held](std::uint8_t key) {
        return std::ranges::find(held, key) == held.end();
    });
    if (keepHeld_) {
        keepHeld_ = false;
        for (const std::uint8_t key : held) {
            if (std::ranges::find(keysKept_, key) == keysKept_.end()) {
                keysKept_.push_back(key);
            }
        }
    }
    keysSent_.clear();
    std::ranges::copy_if(held, std::back_inserter(keysSent_), [this](std::uint8_t key) {
        return std::ranges::find(keysKept_, key) == keysKept_.end();
    });
}

void RemoteInput::keepKeys() {
    keepHeld_ = true;
}

void RemoteInput::releasePointer() {
    mouse_.buttons = 0;
}

void RemoteInput::release() {
    held_ = 0;
    pressedThisFrame_ = 0;
    endedThisFrame_ = 0;
    down_ = 0;
    chorded_ = 0;
    chordedThisFrame_ = 0;
    stickHeld_ = 0;
    axes_.reset();
    axesPad_.clear();
    still();
    touchSticks_ = {};
    touchButtons_ = 0;
    padButtons_ = 0;
    moveRest_ = {};
    mouse_.buttons = 0;
    clicked_ = 0;
    keysSent_.clear();
    keepKeys();
}

} // namespace opensu::app
