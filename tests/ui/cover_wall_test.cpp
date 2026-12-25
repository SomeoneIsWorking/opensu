// CoverWall: a few covers as large as fit, many in two rows, and the scroll through them.
#include "cover_wall.hpp"

#include <cstddef>
#include <cstdio>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu;
using opensu::test::expect;

constexpr ui::Rect place{400.0f, 100.0f, 800.0f, 600.0f};

ui::CoverWall wallOf(std::size_t count, ui::Rect in = place) {
    return ui::CoverWall{
        {.place = in, .count = count, .gap = 16.0f, .leastHeight = 150.0f, .mostWidth = 280.0f}};
}

void aFewAreLargeAndAllInSight() {
    for (std::size_t count = 1; count <= 8; ++count) {
        const ui::CoverWall wall = wallOf(count);
        expect(wall.mostScroll() < 0.001f && wall.inView(0.0f).size() == count, "all in sight");
        const ui::Rect last = wall.cover(count - 1, 0.0f);
        expect(last.right() <= place.right() + 0.01f && last.bottom() <= place.bottom() + 0.01f,
               "inside the place");
    }
    expect(wallOf(1).cover(0, 0.0f).width > wallOf(8).cover(0, 0.0f).width, "one is larger");
}

void manyFillTheWidthAndScroll() {
    const ui::CoverWall wall = wallOf(100);
    const ui::Rect end = wall.cover(wall.columns() - 1, 0.0f);
    expect(end.right() > place.right() - 1.0f && end.right() < place.right() + 1.0f,
           "whole columns to the edge");
    expect(wall.coverHeight() * 2.0f <= place.height, "two rows");
    const float most = wall.mostScroll();
    expect(wall.keepInView(99, 0.0f) == most, "the last at the end");
    expect(wall.keepInView(0, most) == 0.0f, "and back to the first");
    expect(wall.cover(99, most).bottom() < place.bottom() + 0.1f, "whole in sight there");
    expect(wall.inView(most).last == 100 && wall.inView(0.0f).first == 0, "what is in view");
    const ui::Rect tenth = wall.cover(10, 1.0f);
    expect(wall.at(tenth.centreX(), tenth.centreY(), 1.0f) == 10, "the one under a finger");
    expect(!wall.at(place.x - 5.0f, tenth.centreY(), 1.0f), "none beside them");
}

void aLowPlaceHasOneRow() {
    const ui::CoverWall wall = wallOf(100, {0.0f, 0.0f, 800.0f, 200.0f});
    expect(wall.coverHeight() > 150.0f, "not two rows of tiny covers");
}

} // namespace

int main() try {
    aFewAreLargeAndAllInSight();
    manyFillTheWidthAndScroll();
    aLowPlaceHasOneRow();
    std::printf("cover wall: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
