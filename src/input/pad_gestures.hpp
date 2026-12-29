// pad_gestures — a hold or a double tap told from the pads' events: Guide or quick settings held
// alone (`Event::Kind::Held`), and a second tap of Guide or quick settings on the same pad within
// `doubleTapWithin` of the first, with no other button between. The first tap is never held back.
// What a gesture does is `Shortcuts`'. Fed the events `PadChords` lets through.
#pragma once

#include <chrono>
#include <optional>
#include <string>

#include "gamepad/chord_gate.hpp"
#include "gamepad/event.hpp"
#include "shortcuts.hpp"

namespace opensu::input {

inline constexpr std::chrono::milliseconds doubleTapWithin{300};

/// The gesture `event` makes or is a tap of, or nothing.
[[nodiscard]] std::optional<Gesture> gestureOf(const gamepad::Event& event);

class PadGestures {
  public:
    using Clock = gamepad::ChordGate::Clock;

    /// The gesture `event`, heard at `at`, completes.
    [[nodiscard]] std::optional<Gesture> feed(const gamepad::Event& event, Clock::time_point at);

  private:
    struct Tap {
        std::string source;
        Gesture gesture;
        Clock::time_point at;
    };

    /// The tap a second one would complete.
    std::optional<Tap> first_;
};

} // namespace opensu::input
