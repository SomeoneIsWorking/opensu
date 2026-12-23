// The power limit that follows the game: up while the chip draws all it may, down to the draw while
// it does not, and back near the player's temperature.
#include "power_governor.hpp"

#include <algorithm>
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

void withoutAPowerSensor() {
    const host::PerformanceReading none;
    expect(host::governedWatts(none, 28, range, {}) == 30, "no power reading: up to the most");
}

} // namespace

int main() try {
    followsTheDraw();
    keepsCool();
    withoutAPowerSensor();
    std::printf("power governor: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
