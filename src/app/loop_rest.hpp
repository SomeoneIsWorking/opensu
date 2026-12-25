// loop_rest — whether the shell's loop rests: the player is away by the desktop's reckoning
// (`host::DesktopIdle`, or `host::IdleSleep` in openSU's own session) and by openSU's own, whose
// pads the desktop does not see (no input for `host::dimsAfter`), and openSU has nothing of its own
// going on (no game, no remote play, no launch). A resting loop draws a frame only when the clock's
// minute turns, so a dimmed screen keeps the right time, and sleeps between passes until an event,
// a wake from another thread or `restingPass`. It looks for events itself each `eventPoll`: SDL's
// own wait polls every millisecond while a pad is open. An awake loop draws a frame only when it
// would differ from the last one drawn (`ui::Shell::framePrint`) or a game's next picture is due,
// and after a pass that drew none, or nothing but a picture, waits out a frame's time or until the
// next picture is due, told of it by the thread that makes it (`pictureCame`); a screen is laid out
// again only when what it builds from changed
// (`Screen::revision`). Over a game that has the player's input to itself, with nothing of the
// shell's up, the loop passes every `overGamePass` and at once for an event of its own.
#pragma once

#include <atomic>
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

    /// The longest between passes over a game that has the input to itself.
    static constexpr std::chrono::milliseconds overGamePass{250};

    using Clock = std::chrono::steady_clock;

    /// Whether this pass rests at `now`, `away` saying the desktop holds the player away, `busy`
    /// that openSU has something of its own going on and `inputs` how many inputs openSU had so
    /// far (`input::LastDevice::inputs`); each change is logged.
    bool follow(bool away, bool busy, std::uint64_t inputs, Clock::time_point now);
    [[nodiscard]] bool resting() const noexcept {
        return resting_;
    }
    /// Whether this pass draws the frame that prints `print`: while awake when it differs from
    /// the last one `drew` was told of or a new picture of the game's is `due`; at rest when
    /// `minute` (minutes since the epoch) is not the one drawn last.
    bool draws(std::int64_t minute, std::uint64_t print, bool due);
    /// Whether the shell itself changed since the last frame drawn.
    [[nodiscard]] bool changed(std::uint64_t print) const noexcept {
        return drawnPrint_ != print;
    }
    /// The frame that printed `print` was presented.
    void drew(std::uint64_t print) noexcept {
        drawnPrint_ = print;
    }
    /// Sleeps until `pending` says an event waits, `wake` is called or `restingPass` passed.
    void sleep(const std::function<bool()>& pending);
    /// Sleeps until `pending` says an event waits, `heard` or `wake` is called or `overGamePass`
    /// passed.
    void sleepOverGame(const std::function<bool()>& pending);
    /// An event came: ends a `sleepOverGame` under way; callable from any thread.
    void heard();
    /// Sleeps until `pending` says an event waits, `wake` is called, `until`, or the picture `due`
    /// tells of is; `due` is asked again each time `pictureCame` is called.
    void sleep(const std::function<bool()>& pending, Clock::time_point until,
               const std::function<std::optional<Clock::time_point>()>& due);
    /// Ends a `sleep` under way, or the next one at once; callable from any thread.
    void wake();
    /// Has a `sleep` under way look at when the next picture is due; callable from any thread.
    void pictureCame();

  private:
    bool resting_{false};
    std::uint64_t inputs_{0};
    std::optional<Clock::time_point> lastInput_;
    std::optional<std::int64_t> drawnMinute_;
    std::optional<std::uint64_t> drawnPrint_;
    std::mutex wakeMutex_;
    std::condition_variable woke_;
    bool woken_{false};
    /// In `sleepOverGame`; atomic, as a sleep of another kind may hear with the mutex held.
    std::atomic<bool> overGame_{false};
    bool pictureCame_{false};
};

} // namespace opensu::app
