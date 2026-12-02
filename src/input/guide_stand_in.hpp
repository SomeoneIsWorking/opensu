// guide_stand_in — Start and Select held together on one pad for `guideStandInHold` stand in for
// Guide, for a pad whose Guide button stops answering. The pad's events pass unchanged; a Guide
// press from that pad is added once the hold is reached, and its release when either button is let
// go. Pure state with the time passed in.
#pragma once

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "gamepad/event.hpp"

namespace paintedwall::input {

/// How long Start and Select are held together before they count as Guide.
inline constexpr std::chrono::milliseconds guideStandInHold{700};

class GuideStandIn {
  public:
    using Clock = std::chrono::steady_clock;

    /// `events`, heard at `at`, and the Guide edges the holds came to by then.
    [[nodiscard]] std::vector<gamepad::Event> feed(std::vector<gamepad::Event> events,
                                                   Clock::time_point at);

  private:
    struct Held {
        bool start{false};
        bool select{false};
        /// When both were last down together; none while either is up.
        std::optional<Clock::time_point> since;
        /// The Guide press went out and its release has not.
        bool guideDown{false};
    };

    std::map<std::string, Held> pads_;
};

} // namespace paintedwall::input
