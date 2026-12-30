// player_watch — when a guest last played: a button, a key or a click, or a stick, trigger or
// pointer that moved. A stick that drifts or a button something lies on is nobody playing. While
// the guest is warned that the game is about to be suspended, the press that says they are there
// is kept from the game until it is let go. The stream's thread tells it, the main loop asks.
#pragma once

#include <chrono>
#include <cstdint>
#include <mutex>

#include "stream_wire.hpp"

namespace opensu::stream {

/// How long a game was left alone, against how long it may be.
enum class Idleness : std::uint8_t {
    Played,
    /// Less than `idleWarning` is left.
    Warned,
    Over,
};

inline constexpr std::chrono::seconds idleWarning{60};

/// A game last played for `quiet`, which may be left alone for `limit`; zero is for ever.
[[nodiscard]] Idleness idlenessOf(std::chrono::steady_clock::duration quiet,
                                  std::chrono::steady_clock::duration limit);

class PlayerWatch {
  public:
    using Clock = std::chrono::steady_clock;

    /// The guest's stream begins, which counts as playing.
    void begin(Clock::time_point now);
    /// The guest's input as it stands; whether the game gets it.
    [[nodiscard]] bool pad(const wire::PadState& state, Clock::time_point now);
    [[nodiscard]] bool keys(const wire::KeyState& state, Clock::time_point now);
    [[nodiscard]] bool mouse(const wire::MouseState& state, Clock::time_point now);

    [[nodiscard]] Clock::time_point lastPlayed() const;
    /// The guest sees that the game is about to be suspended.
    void warn();

  private:
    /// The guest did something at `now`. Holding `mutex_`.
    void played(Clock::time_point now);
    /// Whether the game gets the input as it stands. Holding `mutex_`.
    [[nodiscard]] bool passes();

    mutable std::mutex mutex_;
    Clock::time_point lastPlayed_;
    /// The input as it stood when the guest last played with it.
    wire::PadState pad_;
    wire::KeyState keys_;
    wire::MouseState mouse_;
    bool warned_{false};
    /// The press that answered the warning is still held.
    bool answering_{false};
};

} // namespace opensu::stream
