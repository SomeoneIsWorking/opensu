// When the shell's loop rests and which of its passes draw.
#include <chrono>
#include <cstdio>
#include <string_view>

#include "app/loop_rest.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::app::LoopRest;

int failures = 0;

void expect(bool condition, std::string_view what) {
    if (!condition) {
        std::printf("FAILED: %.*s\n", static_cast<int>(what.size()), what.data());
        ++failures;
    }
}

const LoopRest::Clock::time_point start{};
const LoopRest::Clock::time_point later = start + opensu::host::dimsAfter;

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

void restingDrawsOncePerMinute() {
    LoopRest rest;
    expect(rest.draws(100) && rest.draws(100), "an awake loop draws every pass");
    rest.follow(true, false, 0, start);
    rest.follow(true, false, 0, later);
    expect(!rest.draws(100), "a resting loop draws nothing within the minute it drew");
    expect(rest.draws(101), "a resting loop draws when the minute turns");
    expect(!rest.draws(101), "and then nothing until the next one");
    rest.follow(false, false, 0, later);
    expect(rest.draws(101), "a woken loop draws at once");
}

} // namespace

int main() try {
    restsOnlyWhenAwayAndIdle();
    padsKeepTheLoopAwake();
    restingDrawsOncePerMinute();
    return failures == 0 ? 0 : 1;
} catch (...) {
    return opensu::test::escaped();
}
