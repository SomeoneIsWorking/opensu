// idle_sleep — idle in openSU's own session, where no desktop does it: with no input for `dim`
// the screen dims, and `sleep` later the machine sleeps through logind. A game, remote play or a
// launch holds both off; hosting games for other devices, or any program's logind sleep block,
// holds off only the sleep. Waking from any sleep counts as input. On a desktop its own power
// management does this, and this is not made.
#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>

#include "backlight.hpp"
#include "desktop_idle.hpp"
#include "power.hpp"

namespace opensu::host {

class IdleSleep {
  public:
    using Clock = std::chrono::steady_clock;

    struct Delays {
        /// Without input until the screen dims: as long as desktops wait.
        Clock::duration dim{dimsAfter};
        /// From the dim until the machine sleeps: 15 minutes in all, Plasma's suspend default.
        Clock::duration sleep{std::chrono::minutes{10}};
    };

    IdleSleep() = default;
    virtual ~IdleSleep() = default;
    IdleSleep(const IdleSleep&) = delete;
    IdleSleep& operator=(const IdleSleep&) = delete;
    IdleSleep(IdleSleep&&) = delete;
    IdleSleep& operator=(IdleSleep&&) = delete;

    /// Takes this pass at `now`: `inputs` is how many inputs openSU had so far
    /// (`input::LastDevice::inputs`), `busy` that a game, remote play or a launch runs,
    /// `staysAwake` that the machine hosts games for other devices. Returns whether the player is
    /// away (the screen dimmed); each change is logged.
    virtual bool follow(std::uint64_t inputs, bool busy, bool staysAwake,
                        Clock::time_point now) = 0;
    /// How often the machine woke from sleep since openSU started, as `follow` saw it.
    [[nodiscard]] virtual std::uint64_t wakes() const = 0;
    [[nodiscard]] virtual Delays delays() const = 0;
    /// Takes `delays` from the next pass on; for the control channel's tests.
    virtual void setDelays(Delays delays) = 0;
};

/// How long the machine has slept since it started; a jump means it just woke.
using SleptSoFar = std::function<IdleSleep::Clock::duration()>;

/// CLOCK_BOOTTIME less CLOCK_MONOTONIC: the time the machine spent asleep since it started.
[[nodiscard]] IdleSleep::Clock::duration bootSlept();

/// Dims through `backlight` (null: no screen to dim) and sleeps through `power`, both outliving it.
[[nodiscard]] std::unique_ptr<IdleSleep> makeIdleSleep(Backlight* backlight, Power& power,
                                                       SleptSoFar slept = bootSlept);

} // namespace opensu::host
