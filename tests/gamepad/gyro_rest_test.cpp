// GyroRestCapture: a pad lying still gives its gyroscope's average, one that moved gives nothing.
#include "gyro_rest.hpp"

#include <cstdint>
#include <cstdio>
#include <optional>

#include "check.hpp"
#include "support/test_main.hpp"

using opensu::gamepad::gyroPerDegree;
using opensu::gamepad::GyroRest;
using opensu::gamepad::GyroRestCapture;
using opensu::gamepad::Motion;
using opensu::test::expect;

namespace {

/// `count` readings that turn at 2 degrees a second about x, a little noise on them.
GyroRestCapture drifting(std::size_t count) {
    GyroRestCapture capture;
    for (std::size_t i = 0; i < count; ++i) {
        const std::int32_t noise = i % 2 == 0 ? 100 : -100;
        capture.add(Motion{
            .gyro = {2 * gyroPerDegree + noise, noise, 0}, .accel = {}, .timestampUs = i + 1});
    }
    return capture;
}

} // namespace

int main() try {
    expect(drifting(40).result() == GyroRest{2 * gyroPerDegree, 0, 0},
           "the rest is what a pad lying still reads on average");
    expect(!drifting(GyroRestCapture::enough - 1).result(), "too few readings give no rest");

    GyroRestCapture repeated;
    for (int i = 0; i < 40; ++i) {
        repeated.add(Motion{.gyro = {}, .accel = {}, .timestampUs = 1});
    }
    expect(repeated.count() == 1, "the same reading again counts once");

    GyroRestCapture moved = drifting(40);
    moved.add(Motion{.gyro = {30 * gyroPerDegree, 0, 0}, .accel = {}, .timestampUs = 99});
    expect(!moved.result(), "a pad that moved gives no rest");
    std::printf("gyro_rest: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
