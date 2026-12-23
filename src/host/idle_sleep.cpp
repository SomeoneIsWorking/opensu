#include "idle_sleep.hpp"

#include <time.h>

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

#include "lucent/log.h"

namespace opensu::host {
namespace {

/// A rise in the time slept smaller than this is the two clocks read a moment apart.
constexpr std::chrono::seconds wakeJump{1};
/// The dimmed brightness, as a part of the player's.
constexpr int dimDivisor{3};
/// How long after a sleep block or a refusal the sleep is tried again.
constexpr std::chrono::seconds retryAfter{30};

std::chrono::nanoseconds read(clockid_t clock) {
    timespec now{};
    ::clock_gettime(clock, &now);
    return std::chrono::seconds{now.tv_sec} + std::chrono::nanoseconds{now.tv_nsec};
}

class LogindIdleSleep final : public IdleSleep {
  public:
    LogindIdleSleep(Backlight* backlight, Power& power, SleptSoFar slept)
        : backlight_{backlight}, power_{power}, slept_{std::move(slept)} {
    }
    ~LogindIdleSleep() override {
        brighten();
    }
    LogindIdleSleep(const LogindIdleSleep&) = delete;
    LogindIdleSleep& operator=(const LogindIdleSleep&) = delete;
    LogindIdleSleep(LogindIdleSleep&&) = delete;
    LogindIdleSleep& operator=(LogindIdleSleep&&) = delete;

    bool follow(std::uint64_t inputs, bool busy, bool staysAwake, Clock::time_point now) override {
        const Clock::duration slept = slept_();
        const bool woke = sleptBefore_ && slept - *sleptBefore_ >= wakeJump;
        sleptBefore_ = slept;
        if (woke) {
            ++wakes_;
            lucent::info("idle", "the machine woke");
        }
        if (!lastInput_ || inputs != inputs_ || busy || woke) {
            inputs_ = inputs;
            lastInput_ = now;
            nextTry_ = now;
            heldOff_.clear();
            brighten();
            return false;
        }
        const Clock::duration quiet = now - *lastInput_;
        if (!dimmed_ && quiet >= delays_.dim) {
            dim();
        }
        if (dimmed_ && nextTry_ && now >= *nextTry_ && !staysAwake &&
            quiet >= delays_.dim + delays_.sleep) {
            sleep(quiet, now);
        }
        return dimmed_;
    }

    [[nodiscard]] std::uint64_t wakes() const override {
        return wakes_;
    }
    [[nodiscard]] Delays delays() const override {
        return delays_;
    }
    void setDelays(Delays delays) override {
        delays_ = delays;
        lucent::info("idle", "dims after {} s without input, sleeps {} s later",
                     std::chrono::duration_cast<std::chrono::seconds>(delays.dim).count(),
                     std::chrono::duration_cast<std::chrono::seconds>(delays.sleep).count());
    }

  private:
    void sleep(Clock::duration quiet, Clock::time_point now) {
        const std::string heldOff = power_.sleepBlocked() ? "a program holds a sleep block"
                                                          : power_.perform(PowerAction::Suspend);
        if (heldOff.empty()) {
            nextTry_.reset();
            lucent::info("idle", "the machine sleeps: no input for {} s",
                         std::chrono::duration_cast<std::chrono::seconds>(quiet).count());
        } else {
            nextTry_ = now + retryAfter;
            if (heldOff != heldOff_) {
                lucent::info("idle", "the idle machine stays awake for now: {}", heldOff);
            }
        }
        heldOff_ = heldOff;
    }

    void dim() {
        dimmed_ = true;
        const std::optional<int> bright =
            backlight_ != nullptr ? backlight_->percent() : std::nullopt;
        if (!bright) {
            lucent::info("idle", "the player is away; no screen here to dim");
            return;
        }
        if (const std::string refused = backlight_->setPercent(std::max(1, *bright / dimDivisor));
            !refused.empty()) {
            lucent::warn("idle", "cannot dim the screen: {}", refused);
            return;
        }
        bright_ = bright;
        lucent::info("idle", "the player is away: the screen dims from {}%", *bright);
    }

    void brighten() {
        if (!dimmed_) {
            return;
        }
        dimmed_ = false;
        const std::optional<int> was = std::exchange(bright_, std::nullopt);
        if (!was) {
            return;
        }
        const int bright = *was;
        if (const std::string refused = backlight_->setPercent(bright); !refused.empty()) {
            lucent::warn("idle", "cannot brighten the screen again: {}", refused);
            return;
        }
        lucent::info("idle", "the player is back: the screen at {}% again", bright);
    }

    Backlight* backlight_;
    Power& power_;
    SleptSoFar slept_;
    Delays delays_;
    std::uint64_t inputs_{0};
    std::uint64_t wakes_{0};
    std::optional<Clock::time_point> lastInput_;
    std::optional<Clock::duration> sleptBefore_;
    bool dimmed_{false};
    /// The player's brightness while the screen is dimmed.
    std::optional<int> bright_;
    /// When the sleep, once due, is next tried; nothing after logind accepted one.
    std::optional<Clock::time_point> nextTry_;
    /// What held the last try off; empty when nothing did.
    std::string heldOff_;
};

} // namespace

IdleSleep::Clock::duration bootSlept() {
    return std::chrono::duration_cast<IdleSleep::Clock::duration>(read(CLOCK_BOOTTIME) -
                                                                  read(CLOCK_MONOTONIC));
}

std::unique_ptr<IdleSleep> makeIdleSleep(Backlight* backlight, Power& power, SleptSoFar slept) {
    return std::make_unique<LogindIdleSleep>(backlight, power, std::move(slept));
}

} // namespace opensu::host
