// The scale that leaves a small display the room the layouts need.
#include "display/scale.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "support/test_main.hpp"

namespace {

using opensu::display::roomyScale;

void expect(float actual, float wanted, const char* what) {
    if (std::abs(actual - wanted) > 0.001F) {
        std::fprintf(stderr, "FAIL: %s: %f\n", what, static_cast<double>(actual));
        std::exit(1);
    }
}

void phoneGetsTheRoom() {
    // An HONOR 600: 2728 x 1264 at 476 dpi.
    expect(roomyScale(2.975F, 1264, 600.0F), 2.1067F, "a phone's scale gives way to the room");
}

void tabletKeepsItsScale() {
    expect(roomyScale(2.0F, 1840, 600.0F), 2.0F, "a display with room keeps its scale");
}

void nothingAsked() {
    expect(roomyScale(2.975F, 1264, 0.0F), 2.975F, "no least size leaves the scale");
    expect(roomyScale(2.975F, 0, 600.0F), 2.975F, "an unknown display leaves the scale");
}

} // namespace

int main() try {
    phoneGetsTheRoom();
    tabletKeepsItsScale();
    nothingAsked();
    std::printf("roomy_scale: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
