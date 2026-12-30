// A streamed game left alone: a drifting stick is nobody playing, and the press that answers the
// warning keeps the game going without reaching it.
#include "stream/player_watch.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>

#include "support/test_main.hpp"

namespace {

using namespace std::chrono_literals;
using opensu::stream::Idleness;
using opensu::stream::PlayerWatch;
namespace wire = opensu::stream::wire;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

} // namespace

int main() try {
    const PlayerWatch::Clock::time_point start{1h};
    PlayerWatch watch;
    watch.begin(start);

    wire::PadState pad;
    pad.leftX = 900;
    expect(watch.pad(pad, start + 5min) && watch.lastPlayed() == start,
           "a worn stick's drift is nobody playing");
    pad.leftX = 30000;
    expect(watch.pad(pad, start + 6min) && watch.lastPlayed() == start + 6min,
           "a stick pushed is somebody");
    pad.leftX = 0;
    pad.buttons = 1;
    expect(watch.pad(pad, start + 7min), "the game gets a press");
    expect(watch.pad(pad, start + 20min) && watch.lastPlayed() == start + 7min,
           "a button something lies on is nobody playing");
    pad.buttons = 0;
    expect(watch.pad(pad, start + 20min), "and its release reaches the game");

    watch.warn();
    pad.buttons = 1;
    expect(!watch.pad(pad, start + 34min) && watch.lastPlayed() == start + 34min,
           "the press that answers the warning counts and stays out of the game");
    pad.buttons = 0;
    expect(watch.pad(pad, start + 34min), "its release passes");
    pad.buttons = 1;
    expect(watch.pad(pad, start + 35min), "and so does the next press");

    expect(opensu::stream::idlenessOf(10h, 0min) == Idleness::Played,
           "a game is left alone for ever while the setting is off");
    expect(opensu::stream::idlenessOf(14min, 15min) == Idleness::Warned &&
               opensu::stream::idlenessOf(15min, 15min) == Idleness::Over,
           "the warning comes before the end");
    std::puts("player_watch: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
