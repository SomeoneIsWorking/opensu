// rumble_relay — a game's rumble carried from the host to a remote player's pads over datagrams,
// which may be lost. The host sends each new rumble, and again every `resendEvery` while one that
// plays until the next goes on, and a stop for `stopRepeatsFor` after it; the guest plays a new
// one, and one that goes on for `heldFor` at a time from each send, so the pads still stop when
// the stop never comes.
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>

#include "gamepad/rumble.hpp"
#include "stream_wire.hpp"

namespace opensu::stream {

/// What the host sends of its game's rumble.
class RumbleSend {
  public:
    using Clock = std::chrono::steady_clock;
    static constexpr std::chrono::milliseconds resendEvery{250};
    static constexpr std::chrono::milliseconds stopRepeatsFor{1000};

    /// The game asked `rumble` of the pad.
    void take(const gamepad::Rumble& rumble);
    /// What is to be sent at `now`, if anything.
    [[nodiscard]] std::optional<wire::Rumble> due(Clock::time_point now);

  private:
    std::optional<wire::Rumble> current_;
    bool fresh_{false};
    Clock::time_point sent_{};
    Clock::time_point stopped_{};
};

/// What the guest's pads play of the rumble heard.
class RumbleReplay {
  public:
    static constexpr std::uint16_t heldFor{1000};

    /// What the pads play for `heard`, if anything: nothing for a repeat of what they play.
    [[nodiscard]] std::optional<gamepad::Rumble> heard(const wire::Rumble& heard);

  private:
    std::optional<std::uint32_t> last_;
};

} // namespace opensu::stream
