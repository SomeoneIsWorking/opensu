// remote_ok — OK on a TV remote, which has few keys: let go, it presses; held, it asks for the
// screen's other actions instead.
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>

namespace opensu::input {

class RemoteOk {
  public:
    using Clock = std::chrono::steady_clock;

    /// Android's own long press takes as long.
    static constexpr std::chrono::milliseconds holdFor{500};

    enum class Said : std::uint8_t {
        Nothing,
        Press,
        /// Held: the screen's other actions, once a hold.
        More,
    };

    /// OK went down at `at`, or repeated while held.
    void down(Clock::time_point at) noexcept;
    void up(Clock::time_point at) noexcept;
    /// What OK said by `now`, once each.
    [[nodiscard]] Said take(Clock::time_point now) noexcept;

  private:
    std::optional<Clock::time_point> since_;
    /// This hold was said already.
    bool told_{false};
    Said said_{Said::Nothing};
};

} // namespace opensu::input
