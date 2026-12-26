// screen_off — the screen and the stick lights off while everything else runs: picked by the
// player, or once nobody touched the machine for the time chosen in Settings
// (`settings::Settings::screenOffAfter`), which waits while a game, remote play or a launch runs.
// A press, a finger, a mouse move, a pad connecting or the machine waking brings both back, and
// the presses until that hand lets go reach nobody (`follow`). Input the control channel injects
// is no touch. The power button is one: while the screen is off, and until the hand that lit it let
// go, openSU has it from logind (`takesPowerButton`), whose sleep would follow the press that
// wakes. The screen is openSU's only as the login session on its Gamescope
// (`screen_power_gamescope.cpp`); elsewhere, and in a hidden run, there is none
// (`screen_power_none.cpp`) and nothing here is offered.
#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>

#include "gamepad/event.hpp"

namespace opensu::app {

/// The screens openSU's session shows on.
class ScreenPower {
  public:
    ScreenPower() = default;
    ScreenPower(const ScreenPower&) = delete;
    ScreenPower& operator=(const ScreenPower&) = delete;
    ScreenPower(ScreenPower&&) = delete;
    ScreenPower& operator=(ScreenPower&&) = delete;
    virtual ~ScreenPower() = default;

    /// Turns them on or off; false when that could not be asked.
    [[nodiscard]] virtual bool set(bool on) = 0;
};

/// The platform's screens when openSU is the login session inside its Gamescope, on that
/// Gamescope's Wayland display `waylandDisplay`, else null; null with a warning when they cannot
/// be switched.
[[nodiscard]] std::unique_ptr<ScreenPower> openScreenPower(bool loginSession, bool insideGamescope,
                                                           const std::string& waylandDisplay);

class ScreenOff {
  public:
    using Clock = std::chrono::steady_clock;

    /// How long the hand that picked it has to let go before a touch counts.
    static constexpr std::chrono::seconds settle{1};
    /// The longest a hand that woke the screen keeps its presses from the shell.
    static constexpr std::chrono::seconds letGo{3};
    /// How long after the waking hand let go the power button stays openSU's: logind reads the same
    /// press by itself, and acts as the button comes up.
    static constexpr std::chrono::seconds powerButtonSettle{1};

    /// What one pass of the loop saw.
    struct Pass {
        /// The pads' events of this pass.
        std::span<const gamepad::Event> pads;
        /// A key, a finger or the mouse's own, not injected.
        bool touched{false};
        /// A key, a button or a finger is down.
        bool held{false};
        /// A game, remote play or a launch runs.
        bool busy{false};
        /// How often the machine woke from sleep so far.
        std::uint64_t wakes{0};
        /// How long without a touch until the screen goes off by itself; zero for never.
        std::chrono::minutes after{0};
    };

    /// `lights` turns the stick lights off (true) and gives them back. A `screen` left off by an
    /// openSU that ended is turned on.
    ScreenOff(std::unique_ptr<ScreenPower> screen, std::function<void(bool off)> lights);
    ~ScreenOff();
    ScreenOff(const ScreenOff&) = delete;
    ScreenOff& operator=(const ScreenOff&) = delete;
    ScreenOff(ScreenOff&&) = delete;
    ScreenOff& operator=(ScreenOff&&) = delete;

    /// Whether openSU can turn this machine's screen off.
    [[nodiscard]] bool offered() const noexcept {
        return screen_ != nullptr;
    }
    /// The player picked it, whatever runs. False when the screen could not be turned off.
    bool turnOff(Clock::time_point now);
    void turnOn(Clock::time_point now);
    /// Takes this pass; false when its presses are only the waking touch, or come while the screen
    /// is off, and reach nobody.
    [[nodiscard]] bool follow(const Pass& pass, Clock::time_point now);

    [[nodiscard]] bool off() const noexcept {
        return off_;
    }
    /// Whether the screen is off by the player's pick, so what runs goes on: the idle machine does
    /// not sleep.
    [[nodiscard]] bool picked() const noexcept {
        return off_ && picked_;
    }
    /// Whether a press of the power button is only to light the screen, not to put the machine to
    /// sleep.
    [[nodiscard]] bool takesPowerButton() const noexcept {
        return off_ || waker_.has_value();
    }
    /// How many passes `follow` kept from the shell, which are the player's all the same.
    [[nodiscard]] std::uint64_t kept() const noexcept {
        return kept_;
    }

  private:
    /// The hand that lit the screen.
    struct Waker {
        /// When it was last down.
        Clock::time_point last;
        bool down{true};
    };

    [[nodiscard]] bool darken(Clock::time_point now, bool picked);
    /// Follows the waking hand until it let go for `powerButtonSettle`.
    void followWaker(bool held, Clock::time_point now);
    /// Follows which pad buttons are down; whether the pads were touched.
    bool notePads(std::span<const gamepad::Event> pads);

    std::unique_ptr<ScreenPower> screen_;
    std::function<void(bool off)> lights_;
    bool off_{false};
    bool picked_{false};
    std::set<std::pair<std::string, gamepad::Button>> padsHeld_;
    std::optional<Clock::time_point> lastTouch_;
    Clock::time_point turnedOff_;
    /// While the waking touch is held: when it began.
    std::optional<Clock::time_point> waking_;
    std::optional<Waker> waker_;
    std::uint64_t wakes_{0};
    std::uint64_t kept_{0};
};

} // namespace opensu::app
