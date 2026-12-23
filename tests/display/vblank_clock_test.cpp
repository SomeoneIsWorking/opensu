// The vblank a present is for: on the display's grid whatever the loop's own time.
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "display/vblank_clock.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::display::VblankClock;
using opensu::test::expect;

constexpr std::uint64_t refresh = 16'666'667;
constexpr std::uint64_t start = 1'000'000'000;

VblankClock::Time at(std::uint64_t ns) {
    return VblankClock::Time{std::chrono::nanoseconds{ns}};
}

/// A clock told and asked in nanoseconds.
class Clock {
  public:
    void shown(std::uint64_t number, std::uint64_t ns) {
        clock_.shown(number, at(ns), std::chrono::nanoseconds{refresh});
    }
    std::uint64_t vblankOf(std::uint64_t number, std::uint64_t ns) {
        const VblankClock::Time given =
            clock_.vblankOf(number, at(ns), std::chrono::nanoseconds{refresh});
        return static_cast<std::uint64_t>(given.time_since_epoch().count());
    }

  private:
    VblankClock clock_;
};

/// How far `ns` is from the vblank grid that starts at `start`, in refreshes.
double offGrid(std::uint64_t ns) {
    const double at = (static_cast<double>(ns) - static_cast<double>(start)) / refresh;
    return std::abs(at - std::round(at));
}

/// A display showing one present each refresh, `depth` of them queued, seen up to 1.3 ms late.
class Display {
  public:
    explicit Display(std::uint64_t depth) : depth_{depth} {
    }
    /// The pass at refresh `at`, `lateNs` after its vblank: the vblank its present is given.
    std::uint64_t pass(std::uint64_t at, std::uint64_t lateNs) {
        const std::uint64_t number = at + depth_;
        const std::uint64_t vblank = start + (at * refresh);
        clock_.shown(at, vblank + (at * 611'953 % 1'300'000));
        return clock_.vblankOf(number, vblank + lateNs);
    }

  private:
    std::uint64_t depth_;
    Clock clock_;
};

void lateLoopMovesNothing() {
    for (const std::uint64_t depth : {1, 2, 3}) {
        Display display{depth};
        std::uint64_t before = 0;
        for (std::uint64_t at = 1; at < 600; ++at) {
            // The loop wakes up to 2 ms after the vblank, and every 50th pass 9 ms after it.
            const std::uint64_t late = at % 50 == 0 ? 9'000'000 : at * 104'729 % 2'000'000;
            const std::uint64_t given = display.pass(at, late);
            if (at > 60) {
                // 0.01 of a refresh is t 0.005 between two real frames at 30 a second.
                expect(offGrid(given) < 0.01, "on the display's vblanks");
                expect(std::llround(static_cast<double>(given - before) / refresh) == 1,
                       "one refresh after the present before");
                const double behind = (static_cast<double>(start + (at * refresh) + late) -
                                       static_cast<double>(given)) /
                                      refresh;
                expect(behind > -0.25 && behind < 2, "near the time of the pass");
            }
            before = given;
        }
    }
}

void missedVblankIsSkipped() {
    Clock clock;
    for (std::uint64_t at = 1; at <= 100; ++at) {
        clock.shown(at, start + (at * refresh));
        (void)clock.vblankOf(at + 1, start + (at * refresh) + 500'000);
    }
    const std::uint64_t before = clock.vblankOf(101, start + (100 * refresh) + 600'000);
    // The next pass stalls past two vblanks; the display still shows present 101.
    clock.shown(101, start + (101 * refresh));
    const std::uint64_t stalled = clock.vblankOf(102, start + (103 * refresh) + 4'000'000);
    expect(std::llround(static_cast<double>(stalled - before) / refresh) == 3,
           "a stall past two vblanks skips two");
    const std::uint64_t after = clock.vblankOf(103, start + (104 * refresh) + 400'000);
    expect(std::llround(static_cast<double>(after - stalled) / refresh) == 1 &&
               offGrid(after) < 0.02,
           "and the next goes on from there, its present not seen yet");
}

void clockWithoutPresents() {
    Clock clock;
    expect(clock.vblankOf(0, start) == start, "none seen: the time asked at");
    clock.shown(1, start);
    expect(clock.vblankOf(2, start + 2'000'000'000) == start + 2'000'000'000, "nor any lately");
}

/// Pictures due once each two refreshes, `jitterNs` about a point of the refresh: how many steps
/// between the vblanks they make were not two.
int unevenSteps(std::uint64_t phaseNs, std::uint64_t jitterNs) {
    VblankClock clock;
    const std::chrono::nanoseconds every{refresh};
    std::int64_t last = -1;
    int uneven = 0;
    for (std::uint64_t picture = 0; picture < 200; ++picture) {
        const std::uint64_t vblank = start + (2 * picture * refresh);
        clock.shown(1 + (2 * picture), at(vblank), every);
        const std::uint64_t due =
            vblank + phaseNs + (picture * 611'953 % (2 * jitterNs)) - jitterNs;
        const auto drawn =
            static_cast<std::uint64_t>(clock.drawAt(at(due), every).time_since_epoch().count());
        expect(drawn >= due && drawn < due + refresh, "drawn when due or at the next vblank");
        // A draw 3 ms before a vblank makes it.
        const auto shows =
            static_cast<std::int64_t>((drawn + 3'000'000 - start + refresh - 1) / refresh);
        uneven += last >= 0 && shows - last != 2 ? 1 : 0;
        last = shows;
    }
    return uneven;
}

void picturesKeepClearOfTheirVblank() {
    for (std::uint64_t phase = 1; phase < 17; ++phase) {
        expect(unevenSteps(phase * 1'000'000, 900'000) <= 2,
               "pictures near a vblank do not take turns making it");
    }
    VblankClock unseen;
    expect(unseen.drawAt(at(start), std::chrono::nanoseconds{refresh}) == at(start),
           "no present seen: when due");
}

/// Each picture planned two refreshes after the vblank the one before was given, the estimate of
/// the vblanks 1.5 ms late once.
void plansComeBackToTheVblanks() {
    VblankClock clock;
    const std::chrono::nanoseconds every{refresh};
    expect(clock.nearest(at(start), every) == at(start), "no present seen: as planned");
    clock.shown(1, at(start), every);
    std::uint64_t given = start + (2 * refresh) + 1'500'000;
    for (std::uint64_t picture = 1; picture < 10; ++picture) {
        const VblankClock::Time planned = clock.nearest(at(given), every);
        given = static_cast<std::uint64_t>(planned.time_since_epoch().count());
        expect(offGrid(given) < 0.01, "a plan's error is not carried into the next");
        expect((given - start + refresh / 2) / refresh == 2 * picture, "and it skips no vblank");
        clock.shown(1 + picture, planned, every);
        given += 2 * refresh;
    }
}

} // namespace

int main() try {
    lateLoopMovesNothing();
    missedVblankIsSkipped();
    clockWithoutPresents();
    picturesKeepClearOfTheirVblank();
    plansComeBackToTheVblanks();
    std::printf("vblank_clock: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
