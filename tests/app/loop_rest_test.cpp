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
    expect(rest.draws(100, 1), "an awake loop draws its first frame");
    rest.drew(1);
    expect(!rest.draws(100, 1), "and not a frame that prints as the one it drew");
    expect(rest.draws(100, 2), "but one that prints otherwise");
    expect(rest.draws(100, 2), "again until it was drawn");
}

void restingDrawsOncePerMinute() {
    LoopRest rest;
    rest.follow(true, false, 0, start);
    rest.follow(true, false, 0, later);
    expect(rest.draws(100, 1), "a resting loop draws when the minute turns");
    rest.drew(1);
    expect(!rest.draws(100, 2), "and nothing else within that minute, whatever changed");
    expect(rest.draws(101, 2), "then again when the minute turns");
    rest.drew(2);
    expect(!rest.draws(101, 3), "and then nothing until the next one");
    rest.follow(false, false, 0, later);
    expect(rest.draws(101, 3), "a woken loop draws what changed at once");
}

} // namespace

int main() try {
    restsOnlyWhenAwayAndIdle();
    padsKeepTheLoopAwake();
    awakeDrawsWhatChanged();
    restingDrawsOncePerMinute();
    return failures == 0 ? 0 : 1;
} catch (...) {
    return opensu::test::escaped();
}
