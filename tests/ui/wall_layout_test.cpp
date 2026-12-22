// Wall's covers: the drawing's columns, what a narrow window and the cover size change, and what a
// scroll keeps in view.
#include "wall_layout.hpp"

#include <cmath>
#include <cstdio>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu;
using opensu::test::expect;

bool near(float a, float b) {
    return std::abs(a - b) < 0.6f;
}

ui::WallLayout::Input drawn() {
    return {.width = 1280.0f, .height = 800.0f, .dp = 1.5f, .count = 100};
}

void theCoversStandAsDrawn() {
    const ui::WallLayout layout{drawn()};
    expect(layout.columns() == 7 && !layout.narrow(), "seven columns beside the sidebar");
    const ui::Rect first = layout.cover(0, 0.0f);
    expect(near(first.x, 68.0f) && near(first.y, 52.0f) && near(first.width, 165.1f) &&
               near(first.height, 247.7f),
           "the first at the drawing's place");
    expect(near(layout.cover(6, 0.0f).right(), 1272.0f), "the last a gap from the edge");
    expect(near(layout.cover(7, 0.0f).y, first.bottom() + 8.0f), "the next row a gap below");
    ui::WallLayout::Input large = drawn();
    large.width = 1920.0f;
    large.height = 1080.0f;
    large.dp = 2.25f;
    expect(ui::WallLayout{large}.columns() == 7, "the same at another resolution");
}

void theCoverSizeChangesTheColumns() {
    ui::WallLayout::Input input = drawn();
    input.iconLevel = ui::maxIconLevel;
    const ui::WallLayout large{input};
    input.iconLevel = ui::minIconLevel;
    const ui::WallLayout small{input};
    expect(large.columns() < 7 && small.columns() > 7, "larger covers are fewer in a row");
    expect(near(small.cover(small.columns() - 1, 0.0f).right(), 1272.0f),
           "and reach the edge whatever their size");
}

void aNarrowWindowGivesTheCoversItsWidth() {
    ui::WallLayout::Input input = drawn();
    input.width = 540.0f;
    input.height = 1200.0f;
    const ui::WallLayout layout{input};
    expect(layout.narrow() && layout.columns() == 3 && near(layout.cover(0, 0.0f).x, 8.0f),
           "no sidebar beside them, three across");
}

void aRowIsKeptWholeInView() {
    const ui::WallLayout layout{drawn()};
    expect(layout.keepInView(1, 0.0f) == 0.0f, "a row in view leaves the scroll alone");
    const float third = layout.keepInView(2, 0.0f);
    expect(third > 0.0f && layout.focused(layout.cover(14, third), 1.0f).bottom() < 800.0f,
           "one cut off comes in whole");
    expect(layout.keepInView(1, third) == third, "going back up does not move until it must");
    expect(layout.keepInView(0, third) == 0.0f, "the first row brings the line back");
    const float last = layout.keepInView(layout.rows() - 1, 0.0f);
    expect(near(last * layout.pitch(), layout.mostScroll() * layout.pitch()) &&
               layout.focused(layout.cover(99, last), 1.0f).bottom() < 800.0f,
           "the last row ends the scroll, its outline in the window");
}

void theFocusedCoverStaysInTheWindow() {
    const ui::WallLayout layout{drawn()};
    const ui::Rect right = layout.focused(layout.cover(6, 0.0f), 1.0f);
    const ui::Rect left = layout.focused(layout.cover(0, 0.0f), 1.0f);
    expect(right.right() + 7.0f <= 1280.01f && left.x - 7.0f >= 59.99f,
           "with its outline, clear of the sidebar and the edge");
    const ui::Rect inner = layout.focused(layout.cover(1, 0.0f), 1.0f);
    expect(near(inner.centreX(), layout.cover(1, 0.0f).centreX()), "elsewhere about its middle");
}

void aPointFindsItsCover() {
    const ui::WallLayout layout{drawn()};
    const ui::Rect cover = layout.cover(16, 1.0f);
    expect(layout.at(cover.centreX(), cover.centreY(), 1.0f) == 16U, "scrolled too");
    expect(!layout.at(20.0f, 300.0f, 0.0f), "the sidebar is no cover");
    const ui::SlotRange seen = layout.inView(1.0f);
    expect(seen.contains(7) && !seen.contains(99) && layout.inView(1.0f, 1).size() > seen.size(),
           "only the rows on the screen, and more when asked");
    ui::WallLayout::Input none = drawn();
    none.count = 0;
    const ui::WallLayout bare{none};
    expect(bare.inView(0.0f).size() == 0 && bare.mostScroll() == 0.0f, "an empty shelf has none");
}

} // namespace

int main() try {
    theCoversStandAsDrawn();
    theCoverSizeChangesTheColumns();
    aNarrowWindowGivesTheCoversItsWidth();
    aRowIsKeptWholeInView();
    theFocusedCoverStaysInTheWindow();
    aPointFindsItsCover();
    std::printf("wall layout: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
