// slow_fill_test — openSU's generator fills in for a slowed remote stream only while it is slowed.
#include "slow_fill.hpp"

#include <cstdio>

#include "support/test_main.hpp"
#include "ui/check.hpp"

using opensu::app::SlowFill;
using opensu::app::slowFill;
using opensu::test::expect;

int main() try {
    expect(slowFill({.allowed = true, .framesPerSecond = 30, .slowed = true}) == SlowFill::Start,
           "a stream slowed to 30 frames a second starts the generator");
    expect(slowFill({.allowed = true, .framesPerSecond = 30}) == SlowFill::Keep,
           "one in a Wi-Fi stall does not, which may be over at once");
    expect(slowFill({.allowed = true, .framesPerSecond = 0}) == SlowFill::Keep,
           "a stream at full rate starts nothing");
    expect(slowFill({.allowed = false, .framesPerSecond = 30, .slowed = true}) == SlowFill::Keep,
           "nothing starts when the player has not allowed it");
    expect(
        slowFill({.allowed = true, .otherwiseBusy = true, .framesPerSecond = 30, .slowed = true}) ==
            SlowFill::Keep,
        "another generator set up or refused is left alone");
    expect(slowFill({.allowed = true, .running = true, .filling = true, .framesPerSecond = 30}) ==
               SlowFill::Keep,
           "the filler keeps running while the stream stays slowed");
    expect(slowFill({.allowed = true, .running = true, .filling = true, .framesPerSecond = 0}) ==
               SlowFill::Stop,
           "the filler stops once the guest asks for all frames again");
    expect(slowFill({.allowed = true, .running = true, .filling = false, .framesPerSecond = 0}) ==
               SlowFill::Keep,
           "a generator the player set up is never stopped by the stream's rate");
    std::puts("slow_fill: all checks passed");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
