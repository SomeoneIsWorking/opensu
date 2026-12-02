// guide_stand_in — Start and Select held together on one pad for `guideStandInHold` stand in for
// Guide, for a pad whose Guide button stops answering. The pad's events pass unchanged. After the
// hold, letting either go is a Guide tap, and another press first presses Guide, released when
// either is let go, so that press plays Guide's chords. Fed where a pad's buttons first become
// Painted Wall's (`PadTranslator`, `SdlPads`). Pure state with the time passed in.
#pragma once

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "event.hpp"

namespace paintedwall::gamepad {

/// How long Start and Select are held together before they count as Guide.
inline constexpr std::chrono::milliseconds guideStandInHold{700};

class GuideStandIn {
  public:
    using Clock = std::chrono::steady_clock;

    /// `events`, heard at `at`, with the Guide edges the holds come to among them.
    [[nodiscard]] std::vector<Event> feed(const std::vector<Event>& events, Clock::time_point at);

  private:
    struct Held {
        bool start{false};
        bool select{false};
        /// When both were last down together; none while either is up.
        std::optional<Clock::time_point> since;
        /// A press during the hold pressed Guide, and its release has not gone out.
        bool guideDown{false};
    };

    std::map<std::string, Held> pads_;
};

} // namespace paintedwall::gamepad
