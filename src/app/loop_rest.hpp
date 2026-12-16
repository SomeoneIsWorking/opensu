// loop_rest — whether the shell's loop rests: the player is away by the desktop's reckoning
// (`host::DesktopIdle`) and by openSU's own, whose pads the desktop does not see (no input for
// `host::dimsAfter`), and openSU has nothing of its own going on (no game, no remote play, no
// launch). A resting loop draws a frame only when the clock's minute turns, so a dimmed screen
// keeps the right time, and sleeps between passes until an event, a wake from another thread or
// `restingPass`. It looks for events itself each `eventPoll`: SDL's own wait polls every
// millisecond while a pad is open. An awake loop draws a frame only when it would differ from the
// last one drawn (`ui::Shell::framePrint`) and waits out a frame's time after a pass that drew
// none. A screen that says what it builds from is not built again while that stays the same; while
// one shown cannot say, once the frame stayed the same for `stillAfter` and openSU has nothing of
// its own going on, the loop passes only each `stillPass`, looking for an event each frame's time.
#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>

#include "host/desktop_idle.hpp"

namespace opensu::app {

class LoopRest {
  public:
    /// The longest a resting loop sleeps between passes, so services that poll still run.
    static constexpr std::chrono::seconds restingPass{1};
    /// How often a resting loop looks for an event.
    static constexpr std::chrono::milliseconds eventPoll{100};
    /// How long the frame stays the same before an awake loop slows to `stillPass`.
    static constexpr std::chrono::milliseconds stillAfter{500};
    /// The longest a still loop waits between passes, so what a service changed shows soon.
    static constexpr std::chrono::milliseconds stillPass{250};

    using Clock = std::chrono::steady_clock;

    /// Whether this pass rests at `now`, `away` saying the desktop holds the player away, `busy`
    /// that openSU has something of its own going on and `inputs` how many inputs openSU had so
    /// far (`input::LastDevice::inputs`); each change is logged.
    bool follow(bool away, bool busy, std::uint64_t inputs, Clock::time_point now);
    [[nodiscard]] bool resting() const noexcept {
        return resting_;
    }
    /// Whether this pass, at `now`, draws the frame that prints `print`: while awake when it
    /// differs from the last one `drew` was told of; at rest when `minute` (minutes since the
    /// epoch) is not the one drawn last.
    bool draws(std::int64_t minute, std::uint64_t print, Clock::time_point now);
    /// How long an awake pass that drew nothing waits, `frame` being a frame's time: `frame`, or
    /// `stillPass` once the frame stayed the same for `stillAfter`, nothing keeps openSU busy and
    /// a screen shown cannot say when what it shows changed (`unreported`).
    [[nodiscard]] Clock::duration pause(Clock::duration frame, Clock::time_point now,
                                        bool unreported) const;
    /// The frame that printed `print` was presented.
    void drew(std::uint64_t print) noexcept {
        drawnPrint_ = print;
    }
    /// Sleeps until `pending` says an event waits, `wake` is called or `restingPass` passed.
    void sleep(const std::function<bool()>& pending);
    /// Sleeps as `sleep` does, but no longer than `longest`, looking for an event each `poll`.
    void sleep(const std::function<bool()>& pending, Clock::duration longest, Clock::duration poll);
    /// Ends a `sleep` under way, or the next one at once; callable from any thread.
    void wake();

  private:
    bool resting_{false};
    bool busy_{false};
    std::optional<std::uint64_t> lastPrint_;
    Clock::time_point changedAt_{};
    std::uint64_t inputs_{0};
    std::optional<Clock::time_point> lastInput_;
    std::optional<std::int64_t> drawnMinute_;
    std::optional<std::uint64_t> drawnPrint_;
    std::mutex wakeMutex_;
    std::condition_variable woke_;
    bool woken_{false};
};

} // namespace opensu::app
