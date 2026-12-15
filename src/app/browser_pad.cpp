#include "browser_pad.hpp"

#include <algorithm>
#include <cmath>

#include <SDL3/SDL_scancode.h>

namespace opensu::app {
namespace {

/// `MouseState`'s span across the stage.
constexpr double pointerSpan = 65535.0;
/// The pointer's speed when a direction is first held and at most, in screens a second, and how
/// much it gains each second held.
constexpr double slowest = 0.12;
constexpr double fastest = 0.9;
constexpr double gainPerSecond = 0.6;
constexpr std::uint8_t leftButton = 1U;
constexpr std::uint8_t rightButton = 4U;

std::uint8_t usage(SDL_Scancode code) {
    return static_cast<std::uint8_t>(code);
}

bool isDirection(gamepad::Button button) {
    return button == gamepad::Button::Up || button == gamepad::Button::Down ||
           button == gamepad::Button::Left || button == gamepad::Button::Right;
}

std::uint8_t pointerButtonOf(gamepad::Button button) {
    if (button == gamepad::Button::A) {
        return leftButton;
    }
    if (button == gamepad::Button::X) {
        return rightButton;
    }
    return 0;
}

} // namespace

std::vector<std::uint8_t> BrowserPad::keysOf(gamepad::Button button) {
    switch (button) {
    case gamepad::Button::B:
        return {usage(SDL_SCANCODE_LALT), usage(SDL_SCANCODE_LEFT)};
    case gamepad::Button::L1:
        return {usage(SDL_SCANCODE_PAGEUP)};
    case gamepad::Button::R1:
        return {usage(SDL_SCANCODE_PAGEDOWN)};
    default:
        return {};
    }
}

double BrowserPad::pointerSpeed(Clock::duration held) {
    const double seconds = std::chrono::duration<double>(held).count();
    return std::min(slowest + (gainPerSecond * std::max(seconds, 0.0)), fastest);
}

BrowserPad::BrowserPad(const display::GameDisplay& stage)
    : screen_{{.waylandDisplay = stage.waylandDisplay, .eiSocket = stage.eiSocket}},
      x_{pointerSpan / 2}, y_{pointerSpan / 2} {
    mouse_.x = static_cast<std::uint16_t>(x_);
    mouse_.y = static_cast<std::uint16_t>(y_);
    screen_.mouse(mouse_);
}

void BrowserPad::button(const gamepad::Event& event, Clock::time_point now) {
    if (isDirection(event.button) || pointerButtonOf(event.button) != 0) {
        steered_ = true;
    }
    const bool steering = std::ranges::any_of(held_, isDirection);
    if (isDirection(event.button)) {
        follow(now);
    }
    std::erase(held_, event.button);
    if (event.pressed) {
        held_.push_back(event.button);
    }
    if (!steering && std::ranges::any_of(held_, isDirection)) {
        since_ = now;
        moved_ = now;
    }
    if (const std::uint8_t pointer = pointerButtonOf(event.button); pointer != 0) {
        const unsigned held = unsigned{mouse_.buttons};
        const unsigned bit = unsigned{pointer};
        mouse_.buttons = static_cast<std::uint8_t>(event.pressed ? (held | bit) : (held & ~bit));
        screen_.mouse(mouse_);
        return;
    }
    sendKeys();
}

void BrowserPad::follow(Clock::time_point now) {
    const auto held = [this](gamepad::Button button) {
        return std::ranges::find(held_, button) != held_.end() ? 1.0 : 0.0;
    };
    const double across = held(gamepad::Button::Right) - held(gamepad::Button::Left);
    const double down = held(gamepad::Button::Down) - held(gamepad::Button::Up);
    if (across == 0.0 && down == 0.0) {
        return;
    }
    const double seconds = std::chrono::duration<double>(now - moved_).count();
    const double step = pointerSpeed(now - since_) * seconds * pointerSpan;
    moved_ = now;
    x_ = std::clamp(x_ + (across * step), 0.0, pointerSpan);
    y_ = std::clamp(y_ + (down * step), 0.0, pointerSpan);
    mouse_.x = static_cast<std::uint16_t>(std::lround(x_));
    mouse_.y = static_cast<std::uint16_t>(std::lround(y_));
    screen_.mouse(mouse_);
}

void BrowserPad::sendKeys() {
    stream::wire::KeyState keys;
    for (const gamepad::Button each : held_) {
        for (const std::uint8_t key : keysOf(each)) {
            if (std::ranges::find(keys.held, key) == keys.held.end()) {
                keys.held.push_back(key);
            }
        }
    }
    screen_.keys(keys);
}

std::optional<std::pair<float, float>> BrowserPad::pointer() const {
    if (!steered_) {
        return std::nullopt;
    }
    return std::pair{static_cast<float>(x_ / pointerSpan), static_cast<float>(y_ / pointerSpan)};
}

void BrowserPad::release() {
    held_.clear();
    mouse_.buttons = 0;
    screen_.release();
}

} // namespace opensu::app
