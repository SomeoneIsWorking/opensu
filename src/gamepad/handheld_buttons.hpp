// handheld_buttons — a handheld's buttons that its drivers send as keys rather than pad buttons,
// played on its built-in pad. The ROG Ally's two beside the screen (hid_asus_ally: `KEY_F16` the
// left one, `KEY_PROG1` the right one) are played as Steam reads them: the left one a Guide tap,
// the right one Guide + A, the quick menu's chord in openSU and in Steam. Each press is a tap, its
// steps `handheldStep` apart as the driver plays its own Guide + A: the driver reports no release
// of its own. Its back buttons, M1 and M2, which opensu-pads has the MCU send as `KEY_F14` and
// `KEY_F15` on its N-KEY keyboard (`device::mapBackButtons`), are held as long as the keys: L4 and
// R4. Pure state with the time passed in.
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

    /// Whether key `code` is one of the buttons beside the screen or the back buttons.
    [[nodiscard]] static bool carries(std::uint16_t code) noexcept;

    /// Hears key `code` go to `value` at `at`: a press beside the screen starts its tap, after any
    /// still playing; a back button goes down or up at once.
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
    /// Back buttons gone down or up, played at the next `due`.
    std::vector<PadEvent> held_;
};

} // namespace opensu::gamepad
