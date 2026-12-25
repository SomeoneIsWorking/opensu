// When the shell's loop rests and which of its passes draw.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <functional>
#include <optional>
#include <string_view>
#include <thread>

#include "app/loop_rest.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::app::LoopRest;
using std::chrono::milliseconds;

int failures = 0;

void expect(bool condition, std::string_view what) {
    if (!condition) {
        std::printf("FAILED: %.*s\n", static_cast<int>(what.size()), what.data());
        ++failures;
    }
}

constexpr LoopRest::Clock::time_point start{};
constexpr LoopRest::Clock::time_point later = start + opensu::host::dimsAfter;

void restsOnlyWhenAwayAndIdle() {
    LoopRest rest;
    expect(!rest.follow(true, false, 0, start), "the loop does not rest before openSU idled");
    expect(!rest.follow(false, false, 0, later), "a player the desktop sees keeps the loop awake");
    expect(!rest.follow(true, true, 0, later), "a game or remote play keeps the loop awake");
    expect(rest.follow(true, false, 0, later), "an away player with nothing running rests it");
    expect(!rest.follow(false, false, 0, later), "the player's return wakes the loop");
}

void padsKeepTheLoopAwake() {
    LoopRest rest;
    rest.follow(true, false, 0, start);
    expect(!rest.follow(true, false, 1, later - std::chrono::seconds{1}),
           "a pad the desktop does not see keeps the loop awake");
    expect(!rest.follow(true, false, 1, later), "for as long again from its last press");
    expect(rest.follow(true, false, 1, later + opensu::host::dimsAfter), "then the loop rests");
    expect(!rest.follow(true, false, 2, later + opensu::host::dimsAfter),
           "and a press wakes it at once");
}

void awakeDrawsWhatChanged() {
    LoopRest rest;
    expect(rest.draws(100, 1, false), "an awake loop draws its first frame");
    rest.drew(1);
    expect(!rest.draws(100, 1, false), "and not a frame that prints as the one it drew");
    expect(rest.draws(100, 2, false), "but one that prints otherwise");
    expect(rest.draws(100, 2, false), "again until it was drawn");
}

void aDuePictureIsDrawn() {
    LoopRest rest;
    rest.drew(1);
    expect(rest.draws(100, 1, true), "a picture that is due is drawn though the print stands");
    rest.follow(true, false, 0, start);
    rest.follow(true, false, 0, later);
    expect(!rest.draws(100, 1, true), "a resting loop draws no picture");
}

/// How long a sleep of up to `longest` took with a picture `due` after its start, told of by
/// another thread once the sleep began.
milliseconds slept(LoopRest& rest, milliseconds longest, std::optional<milliseconds> due) {
    using Clock = LoopRest::Clock;
    const Clock::time_point began = Clock::now();
    std::atomic<bool> came{false};
    std::jthread maker{[&] {
        std::this_thread::sleep_for(milliseconds{10});
        came = true;
        rest.pictureCame();
    }};
    rest.sleep(
        [] {
            return false;
        },
        began + longest,
        [&]() -> std::optional<Clock::time_point> {
            return came && due ? std::optional{began + *due} : std::nullopt;
        });
    return std::chrono::duration_cast<milliseconds>(Clock::now() - began);
}

void aSleepEndsWhenAPictureIsDue() {
    LoopRest rest;
    expect(slept(rest, milliseconds{2000}, milliseconds{60}) < milliseconds{1000},
           "a picture that came ends the sleep when it is due");
    expect(slept(rest, milliseconds{2000}, milliseconds{60}) >= milliseconds{60},
           "and not when it came");
    expect(slept(rest, milliseconds{80}, std::nullopt) >= milliseconds{80},
           "with none due the sleep lasts");
    rest.wake();
    expect(slept(rest, milliseconds{2000}, std::nullopt) < milliseconds{1000},
           "a wake ends it at once");
}

void overAGameItSleepsUntilAnEvent() {
    LoopRest rest;
    const auto sleep = [&rest](const std::function<void()>& meanwhile) {
        const LoopRest::Clock::time_point began = LoopRest::Clock::now();
        std::jthread other{[&meanwhile] {
            std::this_thread::sleep_for(milliseconds{20});
            meanwhile();
        }};
        rest.sleepOverGame([] {
            return false;
        });
        return std::chrono::duration_cast<milliseconds>(LoopRest::Clock::now() - began);
    };
    rest.heard();
    expect(sleep([] {
           }) >= LoopRest::overGamePass,
           "it lasts when nothing comes");
    expect(sleep([&rest] {
               rest.heard();
           }) < milliseconds{200},
           "an event ends it");
    // As SDL tells a watcher of what the check itself pumps.
    rest.follow(true, false, 0, LoopRest::Clock::now());
    rest.sleep([&rest] {
        rest.heard();
        return true;
    });
}

void aSlowEventCheckHoldsUpNoPicture() {
    LoopRest rest;
    std::atomic<bool> asked{false};
    milliseconds told{0};
    std::jthread maker{[&] {
        while (!asked) {
            std::this_thread::yield();
        }
        const auto began = LoopRest::Clock::now();
        rest.pictureCame();
        told = std::chrono::duration_cast<milliseconds>(LoopRest::Clock::now() - began);
    }};
    rest.sleep(
        [&asked] {
            asked = true;
            std::this_thread::sleep_for(milliseconds{400});
            return true;
        },
        LoopRest::Clock::now() + milliseconds{8},
        [] {
            return std::optional<LoopRest::Clock::time_point>{};
        });
    maker.join();
    expect(told < milliseconds{300}, "the thread that made a picture does not wait for the loop");
}

void restingDrawsOncePerMinute() {
    LoopRest rest;
    rest.follow(true, false, 0, start);
    rest.follow(true, false, 0, later);
    expect(rest.draws(100, 1, false), "a resting loop draws when the minute turns");
    rest.drew(1);
    expect(!rest.draws(100, 2, false), "and nothing else within that minute, whatever changed");
    expect(rest.draws(101, 2, false), "then again when the minute turns");
    rest.drew(2);
    expect(!rest.draws(101, 3, false), "and then nothing until the next one");
    rest.follow(false, false, 0, later);
    expect(rest.draws(101, 3, false), "a woken loop draws what changed at once");
}

} // namespace

int main() try {
    restsOnlyWhenAwayAndIdle();
    padsKeepTheLoopAwake();
    awakeDrawsWhatChanged();
    aDuePictureIsDrawn();
    aSleepEndsWhenAPictureIsDue();
    overAGameItSleepsUntilAnEvent();
    aSlowEventCheckHoldsUpNoPicture();
    restingDrawsOncePerMinute();
    return failures == 0 ? 0 : 1;
} catch (...) {
    return opensu::test::escaped();
}
