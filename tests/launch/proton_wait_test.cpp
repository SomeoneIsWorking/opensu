// When a game under Proton has ended though Proton still waits for its prefix.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "launch/proton_wait.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::launch::ProtonWait;
using Programs = std::vector<std::string>;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

} // namespace

int main() try {
    const ProtonWait::Clock::time_point start{};
    const auto at = [start](int seconds) {
        return start + std::chrono::seconds{seconds};
    };
    const Programs starting{"legendary", "umu-run", "python3", "umu.exe"};
    const Programs playing{"umu-run", "python3", "umu.exe", "eldenring.exe"};

    ProtonWait wait;
    expect(!wait.ended(starting, at(0)) && !wait.ended(starting, at(60)),
           "a game not seen yet has not ended");
    expect(!wait.ended(playing, at(61)), "one that runs has not either");
    expect(!wait.ended(starting, at(62)), "a launcher's end is not the game's at once");
    expect(!wait.ended(playing, at(64)), "what it started plays on");
    expect(!wait.ended(starting, at(66)) && !wait.ended(starting, at(68)) &&
               wait.ended(starting, at(69)),
           "the game has ended once its programs are gone a while and Proton waits on");

    ProtonWait direct;
    expect(!direct.ended(Programs{"fumarole", "Game.EXE"}, at(0)) &&
               !direct.ended(Programs{"fumarole"}, at(60)),
           "a launcher with work left after the game is not Proton waiting");
    std::printf("proton_wait: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
