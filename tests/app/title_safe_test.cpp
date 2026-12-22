// A television's interface keeps 5% clear at every edge, and more where the screen covers more.
#include <cstdio>

#include "support/test_main.hpp"
#include "title_safe.hpp"
#include "ui/check.hpp"

namespace {

using gpu2d::ui::Insets;
using opensu::app::titleSafe;
using opensu::test::expect;

void aBareScreenKeepsFivePercent() {
    const Insets safe = titleSafe({}, {1920, 1080});
    expect(safe.left == 96.0F && safe.right == 96.0F, "5% of the width at the sides");
    expect(safe.top == 54.0F && safe.bottom == 54.0F, "5% of the height above and below");
}

void aLargerInsetStays() {
    const Insets safe = titleSafe({.left = 120.0F, .top = 10.0F}, {1920, 1080});
    expect(safe.left == 120.0F, "a cutout deeper than the margin is the inset");
    expect(safe.top == 54.0F && safe.right == 96.0F, "the other edges keep the margin");
}

} // namespace

int main() try {
    aBareScreenKeepsFivePercent();
    aLargerInsetStays();
    std::printf("title_safe: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
