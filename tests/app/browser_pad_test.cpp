// The pad as the browser's mouse and keys: which buttons are keys, and how the pointer speeds up.
#include <chrono>
#include <cstdio>
#include <cstdlib>

#include "browser_pad.hpp"

namespace {

using opensu::app::BrowserPad;
using opensu::gamepad::Button;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

} // namespace

int main() {
    expect(BrowserPad::keysOf(Button::B).size() == 2, "B is Alt+Left, back a page");
    expect(BrowserPad::keysOf(Button::L1).size() == 1 && BrowserPad::keysOf(Button::R1).size() == 1,
           "L1 and R1 are a page up and down");
    expect(BrowserPad::keysOf(Button::A).empty() && BrowserPad::keysOf(Button::X).empty() &&
               BrowserPad::keysOf(Button::Up).empty(),
           "A and X click and the d-pad steers, as no key");
    const double first = BrowserPad::pointerSpeed(std::chrono::seconds{0});
    const double later = BrowserPad::pointerSpeed(std::chrono::milliseconds{500});
    const double held = BrowserPad::pointerSpeed(std::chrono::seconds{10});
    expect(first > 0.0 && first < later && later < held, "the pointer speeds up while held");
    expect(held == BrowserPad::pointerSpeed(std::chrono::seconds{60}), "up to a top speed");
    std::puts("browser_pad: all checks passed");
    return 0;
}
