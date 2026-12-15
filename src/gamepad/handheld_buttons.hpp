// handheld_buttons — a handheld's buttons beside the screen, which its driver sends as keys rather
// than pad buttons (hid_asus_ally: `KEY_F16` the ROG Ally's left one, `KEY_PROG1` its right one),
// played on its built-in pad as Steam reads them: the left one a Guide tap, the right one Guide +
// A, the quick menu's chord in openSU and in Steam. Each press is a tap, its steps `handheldStep`
// apart as the driver plays its own Guide + A: the driver reports no release of its own. Pure
// state with the time passed in.
#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

#include "pad_translator.hpp"

namespace opensu::gamepad {

/// How long each step of a tap lasts.
inline constexpr std::chrono::milliseconds handheldStep{80};

class HandheldButtons {
  public:
    using Clock = std::chrono::steady_clock;

    /// Whether key `code` is one of the buttons.
    [[nodiscard]] static bool carries(std::uint16_t code) noexcept;

    /// Hears key `code` go to `value` at `at`; a press starts its tap, after any still playing.
    void feed(std::uint16_t code, std::int32_t value, Clock::time_point at);

    /// The pad's own key events due by `at`, oldest first, each step closed by `SYN_REPORT`.
    [[nodiscard]] std::vector<PadEvent> due(Clock::time_point at);

    /// When the next step is due; nothing when none waits.
    [[nodiscard]] std::optional<Clock::time_point> next() const;

  private:
    struct Step {
        Clock::time_point at;
        PadEvent event;
    };

    std::deque<Step> steps_;
};

} // namespace opensu::gamepad
