#include "pad_mouse.hpp"

#include <algorithm>
#include <stdexcept>

#include "lucent/log.h"

namespace opensu::app {
namespace {

/// The longest a frame's motion counts for, so a stall does not throw the mouse.
constexpr double longestFrame = 0.1;

} // namespace

PadMouse::PadMouse(const input::ChordSet& chords, std::function<std::unique_ptr<GameMouse>()> open)
    : open_{std::move(open)}, inForce_{chords}, chords_{chords} {
}

void PadMouse::play(const input::ButtonMap& map) {
    gyro_.bind(map.gyroMice());
    sticks_ = map.stickMice();
    clicks_ = map.clicks();
    chordClicks_ = map.chordClicks();
    const std::map held = held_;
    for (const auto& [source, button] : held) {
        const auto click = clicks_.find(source.second);
        const bool chorded = std::ranges::any_of(chordClicks_, [&](const auto& chord) {
            return chord.first.trigger == source.second && chord.second == button;
        });
        if (!chorded && (click == clicks_.end() || click->second != button)) {
            release(source.first, source.second);
        }
    }
    if (sticks_.empty()) {
        pointing_ = false;
    }
}

void PadMouse::end() {
    letGo();
    gyro_.bind({});
    sticks_.clear();
    clicks_.clear();
    chordClicks_.clear();
    mouse_.reset();
    refused_ = false;
    controls_ = false;
    pointing_ = false;
    x_ = 0.5;
    y_ = 0.5;
    followed_.reset();
}

void PadMouse::feed(const std::vector<gamepad::Event>& events, Clock::time_point at) {
    const bool aimed = gyro_.aiming();
    gyro_.feed(events);
    if (gyro_.aiming() != aimed) {
        lucent::info("pads", "the gyro mouse {}", aimed ? "stops aiming" : "aims");
    }
    for (const gamepad::Event& heard : events) {
        if (heard.kind == gamepad::Event::Kind::Disconnected) {
            const std::map held = held_;
            for (const auto& [source, button] : held) {
                if (source.first == heard.source) {
                    release(source.first, source.second);
                }
            }
        }
        const input::PadChords::Result result = chords_.feed({heard}, at);
        for (const gamepad::Event& event : result.events) {
            if (event.kind != gamepad::Event::Kind::Button || event.stick) {
                continue;
            }
            if (event.pressed) {
                press(event.source, event.button);
            } else {
                release(event.source, event.button);
            }
        }
        for (const input::PadChord& chord : result.played) {
            play(heard.source, chord);
        }
        // A chord's trigger is let go unheard past the gate.
        if (heard.kind == gamepad::Event::Kind::Button && !heard.stick && !heard.pressed) {
            release(heard.source, heard.button);
        }
    }
}

void PadMouse::press(const std::string& pad, gamepad::Button button) {
    if (const auto click = clicks_.find(button); click != clicks_.end()) {
        hold(pad, button, click->second);
    }
}

void PadMouse::play(const std::string& pad, const input::PadChord& chord) {
    const auto click = chordClicks_.find(chord);
    if (click != chordClicks_.end() && !inForce_.actionFor(chord)) {
        hold(pad, chord.trigger, click->second);
    }
}

void PadMouse::hold(const std::string& pad, gamepad::Button button, input::MouseButton click) {
    if (!controls_) {
        return;
    }
    if (!holds(click)) {
        waiting_.push_back(Click{click, true});
    }
    held_.insert_or_assign({pad, button}, click);
}

void PadMouse::release(const std::string& pad, gamepad::Button button) {
    const auto found = held_.find({pad, button});
    if (found == held_.end()) {
        return;
    }
    const input::MouseButton click = found->second;
    held_.erase(found);
    if (!holds(click)) {
        waiting_.push_back(Click{click, false});
    }
}

bool PadMouse::holds(input::MouseButton button) const {
    return std::ranges::any_of(held_, [button](const auto& held) {
        return held.second == button;
    });
}

void PadMouse::letGo() {
    held_.clear();
    waiting_.clear();
    for (const input::MouseButton button : down_) {
        mouse_->press(button, false);
    }
    down_.clear();
    gyro_.release();
    counts_.clear();
}

bool PadMouse::open() {
    if (mouse_ || refused_) {
        return mouse_ != nullptr;
    }
    try {
        mouse_ = open_();
        lucent::info("pads", "the pads have the game's mouse");
    } catch (const std::runtime_error& refused) {
        lucent::error("pads", "the pads cannot move the game's mouse: {}", refused.what());
        refused_ = true;
    }
    return mouse_ != nullptr;
}

void PadMouse::follow(bool controls, const Pads& pads, gpu2d::PixelSize picture,
                      Clock::time_point at) {
    const double seconds =
        followed_
            ? std::clamp(std::chrono::duration<double>(at - *followed_).count(), 0.0, longestFrame)
            : 0.0;
    followed_ = at;
    controls_ = controls;
    if (!controls) {
        letGo();
        return;
    }
    const input::MouseNudge nudge = gyro_.move(pads.turns);
    const input::StickPush push = input::stickPush(sticks_, pads.axes);
    const bool idle =
        nudge == input::MouseNudge{} && push == input::StickPush{} && waiting_.empty();
    if ((idle && !pointing_) || !open() || !mouse_->ready()) {
        return;
    }
    move(nudge, push, seconds, picture);
    if (!waiting_.empty()) {
        const Click click = waiting_.front();
        waiting_.pop_front();
        if (const int notches = input::wheelNotches(click.button); notches != 0) {
            if (click.down) {
                mouse_->turn(notches);
                lucent::info("pads", "{}", input::describe(click.button));
            }
            return;
        }
        mouse_->press(click.button, click.down);
        lucent::info("pads", "{} {}", input::describe(click.button), click.down ? "down" : "up");
        if (click.down) {
            down_.insert(click.button);
        } else {
            down_.erase(click.button);
        }
    }
}

void PadMouse::move(const input::MouseNudge& nudge, const input::StickPush& push, double seconds,
                    gpu2d::PixelSize picture) {
    if (mouse_->hidesCursor() || picture.width <= 0 || picture.height <= 0) {
        pointing_ = false;
        counts_.add(push.x * seconds * countsPerSecond, push.y * seconds * countsPerSecond);
        const input::MouseNudge pushed = counts_.take();
        const input::MouseNudge total{nudge.dx + pushed.dx, nudge.dy + pushed.dy};
        if (total != input::MouseNudge{}) {
            mouse_->nudge(total.dx, total.dy);
        }
        return;
    }
    pointing_ = pointing_ || push != input::StickPush{};
    if (!pointing_) {
        if (nudge != input::MouseNudge{}) {
            mouse_->nudge(nudge.dx, nudge.dy);
        }
        return;
    }
    const double pixels = seconds * heightsPerSecond * picture.height;
    const double x = std::clamp(x_ + ((nudge.dx + (push.x * pixels)) / picture.width), 0.0, 1.0);
    const double y = std::clamp(y_ + ((nudge.dy + (push.y * pixels)) / picture.height), 0.0, 1.0);
    if (x != x_ || y != y_) {
        x_ = x;
        y_ = y;
        mouse_->point(x_, y_);
    }
}

std::optional<std::pair<float, float>> PadMouse::pointer() const {
    if (!pointing_ || !controls_) {
        return std::nullopt;
    }
    return std::pair{static_cast<float>(x_), static_cast<float>(y_)};
}

void PadMouse::yield(double x, double y) {
    x_ = std::clamp(x, 0.0, 1.0);
    y_ = std::clamp(y, 0.0, 1.0);
    pointing_ = false;
}

} // namespace opensu::app
