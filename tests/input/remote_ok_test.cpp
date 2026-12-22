// OK on a TV remote: a press when let go, the other actions once held.
#include "input/remote_ok.hpp"

#include <chrono>
#include <cstdio>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using namespace std::chrono_literals;
using opensu::input::RemoteOk;
using opensu::test::expect;
using Said = RemoteOk::Said;

constexpr RemoteOk::Clock::time_point start{};

void aTapPresses() {
    RemoteOk ok;
    ok.down(start);
    expect(ok.take(start + 100ms) == Said::Nothing, "nothing is said while it may become a hold");
    ok.up(start + 120ms);
    expect(ok.take(start + 130ms) == Said::Press, "let go, it presses");
    expect(ok.take(start + 140ms) == Said::Nothing, "once");
}

void aHoldAsksForMore() {
    RemoteOk ok;
    ok.down(start);
    ok.down(start + 400ms);
    expect(ok.take(start + 500ms) == Said::More, "a repeat does not start the hold again");
    expect(ok.take(start + 900ms) == Said::Nothing, "a hold is told once");
    ok.up(start + 1000ms);
    expect(ok.take(start + 1001ms) == Said::Nothing, "and letting go of it presses nothing");
    ok.down(start + 2000ms);
    ok.up(start + 2700ms);
    expect(ok.take(start + 2700ms) == Said::More, "a hold within one long frame is one too");
}

} // namespace

int main() try {
    aTapPresses();
    aHoldAsksForMore();
    std::puts("remote_ok: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
