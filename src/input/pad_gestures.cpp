#include "pad_gestures.hpp"

namespace opensu::input {

std::optional<Gesture> gestureOf(const gamepad::Event& event) {
    const bool held = event.kind == gamepad::Event::Kind::Held;
    if (!held && (event.kind != gamepad::Event::Kind::Button || !event.pressed)) {
        return std::nullopt;
    }
    if (event.button == gamepad::Button::Guide) {
        return held ? Gesture::HoldGuide : Gesture::DoubleTapGuide;
    }
    if (event.button == gamepad::Button::QuickMenu) {
        return held ? Gesture::HoldQuickMenu : Gesture::DoubleTapQuickMenu;
    }
    return std::nullopt;
}

std::optional<Gesture> PadGestures::feed(const gamepad::Event& event, Clock::time_point at) {
    const std::optional<Gesture> gesture = gestureOf(event);
    if (!gesture) {
        if (event.kind == gamepad::Event::Kind::Button && event.pressed && !event.stick) {
            first_.reset();
        }
        return std::nullopt;
    }
    if (event.kind == gamepad::Event::Kind::Held) {
        first_.reset();
        return gesture;
    }
    if (first_ && first_->source == event.source && first_->gesture == *gesture &&
        at - first_->at < doubleTapWithin) {
        first_.reset();
        return gesture;
    }
    first_ = Tap{event.source, *gesture, at};
    return std::nullopt;
}

} // namespace opensu::input
