// The shapes' colour and size arithmetic.
#include "round_shape.hpp"

#include <cstdio>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::test::expect;
using opensu::test::near;
using opensu::ui::Colour;
using opensu::ui::Rect;
using opensu::ui::RoundRect;

bool same(Colour a, Colour b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

void coloursMix() {
    const Colour from{0, 100, 200, 255};
    const Colour to{100, 200, 0, 55};
    expect(same(opensu::ui::mix(from, to, 0.5f), Colour{50, 150, 100, 155}),
           "half way of each channel");
    expect(same(opensu::ui::mix(from, to, 2.0f), to), "no further than the end");
    expect(opensu::ui::withAlpha(from, 0.2f).a == 51, "alpha scales");
}

void shapesGrow() {
    const RoundRect shape{Rect{10.0f, 10.0f, 40.0f, 20.0f}, 6.0f};
    const RoundRect smaller = shape.grown(-8.0f);
    near(smaller.radius, 0.0f, "a radius stops at none");
    near(smaller.rect.width, 24.0f, "both sides move");
    near(shape.grown(2.0f).radius, 8.0f, "the radius follows");
}

} // namespace

int main() try {
    coloursMix();
    shapesGrow();
    std::printf("round_shape: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
