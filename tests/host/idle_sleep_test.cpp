// Idle in openSU's own session: dims after the dim delay, sleeps after the sleep delay, holds off
// while busy, keeps awake while hosting, and takes a wake as input.
#include "host/idle_sleep.hpp"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>

#include "support/test_main.hpp"

namespace {

using opensu::host::IdleSleep;
using Clock = IdleSleep::Clock;
using std::chrono::minutes;
using std::chrono::seconds;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

class FakeBacklight final : public opensu::host::Backlight {
  public:
    int level{60};
    std::optional<int> percent() override {
        return level;
    }
    std::string setPercent(int percent) override {
        level = percent;
        return {};
    }
};

class FakePower final : public opensu::host::Power {
  public:
    int suspends{0};
    bool blocked{false};
    std::string refusal;
    std::string perform(opensu::host::PowerAction action) override {
        if (!refusal.empty()) {
            return refusal;
        }
        suspends += action == opensu::host::PowerAction::Suspend ? 1 : 0;
        return {};
    }
    bool sleepBlocked() override {
        return blocked;
    }
};

struct Rig {
    FakeBacklight backlight;
    FakePower power;
    Clock::duration slept{};
    std::unique_ptr<IdleSleep> idle{opensu::host::makeIdleSleep(&backlight, power, [this] {
        return slept;
    })};
};

void dimsThenSleepsThenWakes() {
    Rig rig;
    const Clock::time_point start{};
    expect(!rig.idle->follow(0, false, false, start), "awake at start");
    expect(!rig.idle->follow(0, false, false, start + minutes{4}), "awake before the dim delay");
    expect(rig.idle->follow(0, false, false, start + minutes{5}), "away at the dim delay");
    expect(rig.backlight.level == 20, "the screen dims to a third");
    expect(rig.power.suspends == 0, "no sleep at the dim");
    rig.idle->follow(0, false, false, start + minutes{15});
    rig.idle->follow(0, false, false, start + minutes{16});
    expect(rig.power.suspends == 1, "one sleep at 15 minutes");
    rig.slept += minutes{30};
    expect(!rig.idle->follow(0, false, false, start + minutes{16}), "a wake is input");
    expect(rig.backlight.level == 60, "the screen is bright again");
    rig.idle->follow(0, false, false, start + minutes{31});
    expect(rig.power.suspends == 2, "sleeps again 15 minutes after the wake");
}

void inputAndBusyHoldOff() {
    Rig rig;
    const Clock::time_point start{};
    rig.idle->follow(0, false, false, start);
    rig.idle->follow(0, false, false, start + minutes{5});
    expect(!rig.idle->follow(1, false, false, start + minutes{6}), "input wakes the player");
    expect(rig.backlight.level == 60, "input brightens the screen");
    expect(!rig.idle->follow(1, true, false, start + minutes{30}), "a game holds off the dim");
    expect(!rig.idle->follow(1, false, false, start + minutes{34}), "the delay starts after it");
    expect(rig.idle->follow(1, false, false, start + minutes{35}), "dims 5 minutes after it");
    expect(rig.power.suspends == 0, "no sleep while busy");
}

void hostingDimsButStaysAwake() {
    Rig rig;
    const Clock::time_point start{};
    rig.idle->follow(0, false, true, start);
    expect(rig.idle->follow(0, false, true, start + minutes{20}), "dims while hosting");
    expect(rig.power.suspends == 0, "hosting keeps the machine awake");
    rig.idle->follow(0, false, false, start + minutes{21});
    expect(rig.power.suspends == 1, "sleeps once hosting ends");
}

void aSleepBlockHoldsOffTheSleep() {
    Rig rig;
    const Clock::time_point start{};
    rig.power.blocked = true;
    rig.idle->follow(0, false, false, start);
    expect(rig.idle->follow(0, false, false, start + minutes{15}), "dims under a sleep block");
    rig.idle->follow(0, false, false, start + minutes{60});
    expect(rig.power.suspends == 0, "a sleep block keeps the machine awake");
    rig.power.blocked = false;
    rig.idle->follow(0, false, false, start + minutes{61});
    rig.idle->follow(0, false, false, start + minutes{62});
    expect(rig.power.suspends == 1, "sleeps once, after the block is released");
}

void aRefusedSleepIsTriedAgain() {
    Rig rig;
    const Clock::time_point start{};
    rig.power.refusal = "Access denied";
    rig.idle->follow(0, false, false, start);
    rig.idle->follow(0, false, false, start + minutes{15});
    rig.power.refusal.clear();
    rig.idle->follow(0, false, false, start + minutes{15} + seconds{10});
    expect(rig.power.suspends == 0, "not at once");
    rig.idle->follow(0, false, false, start + minutes{15} + seconds{30});
    expect(rig.power.suspends == 1, "30 s after the refusal");
}

void shortenedDelays() {
    Rig rig;
    rig.idle->setDelays({.dim = seconds{30}, .sleep = seconds{30}});
    const Clock::time_point start{};
    rig.idle->follow(0, false, false, start);
    expect(rig.idle->follow(0, false, false, start + seconds{30}), "dims at 30 s");
    rig.idle->follow(0, false, false, start + seconds{60});
    expect(rig.power.suspends == 1, "sleeps at 60 s");
}

void brightensWhenGone() {
    Rig rig;
    const Clock::time_point start{};
    rig.idle->follow(0, false, false, start);
    rig.idle->follow(0, false, false, start + minutes{5});
    rig.idle.reset();
    expect(rig.backlight.level == 60, "quitting while dimmed brightens the screen");
}

} // namespace

int main() try {
    dimsThenSleepsThenWakes();
    inputAndBusyHoldOff();
    hostingDimsButStaysAwake();
    aSleepBlockHoldsOffTheSleep();
    aRefusedSleepIsTriedAgain();
    shortenedDelays();
    brightensWhenGone();
    std::puts("idle_sleep: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
