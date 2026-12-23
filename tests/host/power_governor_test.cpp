// The power limit that follows the game: up while the chip draws all it may, down to the draw while
// it does not, and back near the player's temperature.
#include "power_governor.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <optional>
#include <stdexcept>

#include "support/test_main.hpp"

namespace {

using namespace opensu;

void expect(bool condition, const char* what) {
    if (!condition) {
        throw std::runtime_error{what};
    }
}

constexpr host::PowerRange range{.lowest = 7, .highest = 30};

/// A chip that wants `wanted` watts at `celsius` degrees, its limit at `from` to begin with.
struct Chip {
    int from{};
    int wanted{};
    int celsius{};
};

/// The limit held after twenty readings of `chip`.
int settled(const Chip& chip, std::optional<int> warmest) {
    int watts = chip.from;
    for (int i = 0; i < 20; ++i) {
        host::PerformanceReading reading;
        reading.packageWatts = std::min(chip.wanted, watts);
        reading.cpuCelsius = chip.celsius;
        watts = host::governedWatts(reading, watts, range, warmest);
    }
    return watts;
}

void followsTheDraw() {
    expect(settled({.from = 10, .wanted = 100, .celsius = 60}, {}) == 30,
           "a game that takes all it may is given the most");
    const int light = settled({.from = 30, .wanted = 9, .celsius = 60}, {});
    expect(light > 9 && light <= 15, "a light one is held just above its draw");
    expect(settled({.from = light, .wanted = 9, .celsius = 60}, {}) == light,
           "and the limit then rests");
    expect(settled({.from = 30, .wanted = 1, .celsius = 60}, {}) == range.lowest,
           "never under the machine's least");
}

void keepsCool() {
    expect(settled({.from = 30, .wanted = 100, .celsius = 90}, 80) == range.lowest,
           "too warm, it is lowered until it cools");
    expect(settled({.from = 20, .wanted = 100, .celsius = 78}, 80) == 20,
           "near the temperature it is not raised");
    expect(settled({.from = 20, .wanted = 100, .celsius = 60}, 80) == 30, "cool, it is");
}

/// The ROG Ally's chip as measured on 2026-12-23: 68 °C at 15 W, 77 °C at 22 W, 94 °C at 35 W, and
/// a boost over the sustained limit that starts afresh with every limit written.
struct Ally {
    int sustained{};
    int boost{};
    double celsius{60};
    int boostLeft{60};

    [[nodiscard]] int draw(int cap) const {
        const int most = boostLeft > 0 ? boost : sustained;
        return cap != 0 ? std::min(most, cap) : most;
    }
    void second(int cap) {
        celsius += (48 + 1.32 * draw(cap) - celsius) / 15;
        boostLeft = std::max(boostLeft - 1, 0);
    }
};

void aHeavyGameIsHeldSteady(int sustained, int boost) {
    Ally chip{.sustained = sustained, .boost = boost};
    host::HeatLimit heat;
    host::HeatLimit::TimePoint now{std::chrono::hours{1}};
    int writes = 0;
    for (int second = 0; second < 900; ++second, now += std::chrono::seconds{1}) {
        const int before = heat.watts();
        if (second % 2 == 0) {
            host::PerformanceReading reading;
            reading.cpuCelsius = static_cast<int>(std::lround(chip.celsius));
            reading.packageWatts = chip.draw(before);
            if (heat.next(reading, {.celsius = 75, .sustained = sustained, .lowest = range.lowest},
                          now) != before) {
                chip.boostLeft = 60;
                writes += second > 120 ? 1 : 0;
            }
        }
        chip.second(heat.watts());
        if (second > 120) {
            expect(chip.celsius < 77, "it stays at the temperature");
            expect(chip.draw(heat.watts()) >= std::min(sustained, 17),
                   "and is never cut under what it can keep");
        }
    }
    expect(writes <= 6, "the limit rests once it is found");
}

void theHeatLimitWaitsForAnAnswer() {
    constexpr host::HeatLimit::Bounds bounds{
        .celsius = 75, .sustained = 15, .lowest = range.lowest};
    host::HeatLimit heat;
    host::HeatLimit::TimePoint now{std::chrono::hours{1}};
    const auto play = [&](int celsius, std::optional<int> watts, int seconds) {
        host::PerformanceReading reading;
        reading.cpuCelsius = celsius;
        reading.packageWatts = watts;
        for (int i = 0; i < seconds; i += 2, now += std::chrono::seconds{2}) {
            heat.next(reading, bounds, now);
        }
        return heat.watts();
    };
    expect(play(75, 22, 60) == 0, "at the temperature nothing is held back");
    expect(play(77, 22, 2) == 0 && play(74, 22, 2) == 0, "nor for one warm reading");
    expect(play(77, 22, 6) == 20, "a warm chip gets a little less than it draws");
    expect(play(77, 20, 8) == 20 && play(77, 20, 8) == 18, "and less again only after a while");
    expect(play(73, 18, 120) == 18, "near the temperature the limit rests");
    expect(play(70, 15, 120) == 18, "and while something else holds the chip");
    expect(play(70, 18, 22) == 19, "cool and at the limit, it gets a watt more");
    expect(play(65, 19, 8) == 22, "with much room it gets more, and sooner");
    expect(play(60, 6, 30) == 0, "a game that wants little is not held");
    expect(play(84, 20, 4) == 0, "a spike while a game loads costs nothing");
    play(70, 20, 2);
    expect(play(81, 16, 6) == 15, "a hot chip loses its boosts before its lasting power");
    expect(play(94, 15, 6) == range.lowest && play(94, 7, 60) == range.lowest,
           "then as much as it takes, never under the machine's least");
    expect(heat.next({}, bounds, now) == range.lowest, "an unread temperature changes nothing");
}

void withoutAPowerSensor() {
    const host::PerformanceReading none;
    expect(host::governedWatts(none, 28, range, {}) == 30, "no power reading: up to the most");
}

} // namespace

int main() try {
    followsTheDraw();
    keepsCool();
    withoutAPowerSensor();
    theHeatLimitWaitsForAnAnswer();
    aHeavyGameIsHeldSteady(15, 22);
    aHeavyGameIsHeldSteady(22, 32);
    aHeavyGameIsHeldSteady(30, 43);
    std::printf("power governor: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
