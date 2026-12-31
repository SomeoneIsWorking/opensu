// slow_fill — when openSU's frame generator fills in for a remote stream that slowed: it starts
// once the guest asks the host for fewer frames because the link does not carry more, and stops
// once the guest asks for all of them again, since a generator left running holds every picture
// back a frame for nothing.
#pragma once

#include <cstdint>

namespace opensu::app {

enum class SlowFill : std::uint8_t { Keep, Start, Stop };

struct SlowFillState {
    /// The player lets openSU's generator fill in for a slowed stream.
    bool allowed{false};
    /// A generator runs, and whether it is the one started for a slowed stream.
    bool running{false};
    bool filling{false};
    /// Another generator is set up or asked for, or one was refused: neither starts nor stops it.
    bool otherwiseBusy{false};
    /// The frame rate the guest asks for; 0 is all of them.
    std::uint8_t framesPerSecond{0};
    /// It asks for fewer for more than a passing stall (`stream::GuestFit::slowed`).
    bool slowed{false};
};

[[nodiscard]] constexpr SlowFill slowFill(const SlowFillState& state) noexcept {
    if (state.running) {
        return state.filling && state.framesPerSecond == 0 ? SlowFill::Stop : SlowFill::Keep;
    }
    if (!state.allowed || state.otherwiseBusy || state.framesPerSecond == 0 || !state.slowed) {
        return SlowFill::Keep;
    }
    return SlowFill::Start;
}

} // namespace opensu::app
