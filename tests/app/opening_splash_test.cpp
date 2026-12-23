// The session's opening fade: whole until the shell is ready, gone after its length, not skipped by
// a slow frame.
#include <chrono>
#include <cstdio>
#include <string_view>

#include "app/opening_splash.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::app::OpeningFade;
using namespace std::chrono_literals;

int failures = 0;

void expect(bool condition, std::string_view what) {
    if (!condition) {
        std::printf("FAILED: %.*s\n", static_cast<int>(what.size()), what.data());
        ++failures;
    }
}

constexpr OpeningFade::Clock::time_point start{};

void fadesOverItsLength() {
    OpeningFade fade;
    expect(fade.next(start, true) == 1.0F, "the first frame is the splash itself");
    float before = 1.0F;
    OpeningFade::Clock::time_point now = start;
    while (now < start + OpeningFade::length) {
        expect(!fade.over(), "it is not over before its length");
        now += 10ms;
        const float left = fade.next(now, true);
        expect(left < before, "each frame leaves less of it");
        before = left;
    }
    expect(fade.over() && before == 0.0F, "after its length nothing is left");
}

void aSlowFrameDoesNotSkipIt() {
    OpeningFade fade;
    static_cast<void>(fade.next(start, true));
    expect(fade.next(start + 3s, true) > 0.9F, "a slow frame moves it on by one step only");
    expect(!fade.over(), "and does not end it");
}

void waitsForTheShellButNotForever() {
    OpeningFade fade;
    static_cast<void>(fade.next(start, false));
    expect(fade.next(start + 1s, false) == 1.0F, "it stays while the shell is not ready");
    expect(fade.up() == 1s, "and knows how long it has been up");
    static_cast<void>(fade.next(start + OpeningFade::longestHold, false));
    expect(fade.next(start + OpeningFade::longestHold + 30ms, false) < 1.0F,
           "a shell that never gets ready is not waited for past the longest hold");
}

} // namespace

int main() try {
    fadesOverItsLength();
    aSlowFrameDoesNotSkipIt();
    waitsForTheShellButNotForever();
    return failures == 0 ? 0 : 1;
} catch (...) {
    return opensu::test::escaped();
}
