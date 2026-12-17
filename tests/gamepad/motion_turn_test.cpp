// A pad's turn from its motion reports: each report's rate over the time since the one before, by
// the reports' own clock, across its wrap, with a long gap counted as none.
#include "gamepad/motion_turn.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu::gamepad;
using opensu::test::expect;

Motion report(std::uint64_t timestampUs, std::int32_t pitch, std::int32_t yaw,
              std::int32_t roll = 0) {
    Motion motion;
    motion.gyro = {pitch, yaw, roll};
    motion.timestampUs = timestampUs;
    return motion;
}

bool near(double value, double wanted) {
    return std::abs(value - wanted) < 1e-9;
}

void reportsAddUp() {
    TurnTally tally;
    tally.add(report(1'000, 0, 90 * gyroPerDegree));
    expect(tally.take() == Turn{}, "the first report has nothing before it to count from");
    // 200 reports a second, 5 ms apart, turning 90 degrees a second to the left.
    for (std::uint64_t i = 1; i <= 200; ++i) {
        tally.add(report(1'000 + i * 5'000, -45 * gyroPerDegree, 90 * gyroPerDegree));
    }
    const Turn turned = tally.take();
    expect(near(turned.degrees[1], 90.0) && near(turned.degrees[0], -45.0) &&
               near(turned.degrees[2], 0.0),
           "a second of reports adds up to a second's turn, axis by axis");
    expect(tally.take() == Turn{}, "and is taken once");
}

void theClockWraps() {
    TurnTally tally;
    tally.add(report(0xFFFF'F000U, 0, gyroPerDegree));
    // 0x1000 = 4096 microseconds after, across the 32-bit wrap.
    tally.add(report(0x0000'0000U, 0, gyroPerDegree));
    expect(near(tally.take().degrees[1], 4096.0 / 1'000'000.0),
           "the reports' clock carries across its wrap");
}

void aGapIsNotATurn() {
    TurnTally tally;
    tally.add(report(10'000, 0, 0));
    tally.add(report(10'000 + TurnTally::longestGapUs + 1, 0, 100 * gyroPerDegree));
    expect(tally.take() == Turn{}, "a report after the sensors stopped counts no turn");
    tally.add(report(10'000 + TurnTally::longestGapUs + 1'001, 0, 100 * gyroPerDegree));
    expect(near(tally.take().degrees[1], 0.1), "the next one counts from it");
    tally.add(report(10'000 + TurnTally::longestGapUs + 1'001, 0, 100 * gyroPerDegree));
    expect(tally.take() == Turn{}, "a report at the same time adds nothing");
}

} // namespace

int main() try {
    reportsAddUp();
    theClockWraps();
    aGapIsNotATurn();
    std::printf("motion_turn: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
