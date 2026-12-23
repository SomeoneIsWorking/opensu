// Split's parts: the drawing's places, a finger's wider rows, the page over the list on a tall
// window, the boxes, and what a scroll keeps in view.
#include "split_layout.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu;
using opensu::test::expect;

bool near(float a, float b) {
    return std::abs(a - b) < 0.6f;
}

ui::SplitLayout::Input drawn() {
    return {.width = 1280.0f, .height = 800.0f, .dp = 1.5f, .rowText = 23.25f};
}

void thePageStandsBesideTheListAsDrawn() {
    const ui::SplitLayout layout{drawn()};
    expect(!layout.tall() && near(layout.unit(), 1.0f), "the drawing's own size");
    expect(near(layout.panel().right(), 400.0f) && near(layout.panel().height, 800.0f),
           "the list at the left, from top to bottom");
    expect(layout.rowsInView() == 17, "seventeen names at once");
    expect(near(layout.cover().x, 436.0f) && near(layout.cover().width, 196.0f) &&
               near(layout.cover().height, 294.0f),
           "the cover beside it");
    expect(near(layout.art().x, 400.0f) && near(layout.art().right(), 1280.0f),
           "the art over the page alone");
    expect(layout.versionsTop() + ui::SplitLayout::chipHeight < 800.0f, "the versions fit");
    const std::vector<ui::Rect> boxes = layout.stats(4);
    expect(boxes.size() == 4 && near(boxes.front().x, 436.0f) &&
               near(boxes.back().right(), layout.pageRight()),
           "the boxes share the page's width");
}

void aLargerWindowScalesIt() {
    ui::SplitLayout::Input input = drawn();
    input.width = 1920.0f;
    input.height = 1080.0f;
    input.dp = 2.25f;
    input.rowText = 34.875f;
    const ui::SplitLayout layout{input};
    expect(near(layout.unit(), 1.5f) && near(layout.panel().right(), 600.0f), "all by one measure");
    expect(layout.cover().y > 0.0f && layout.versionsTop() < 1080.0f, "nothing off the window");
}

void aRowFollowsItsText() {
    ui::SplitLayout::Input input = drawn();
    const ui::SplitLayout layout{input};
    const ui::Rect row = layout.row(0, 0.0f);
    const ui::Rect thumb = layout.thumb(row);
    expect(near(layout.rowText(), 23.25f) && near(layout.pitch(), 43.25f),
           "the size asked for, and the row round it");
    expect(thumb.y > row.y && thumb.bottom() < row.bottom(), "the small cover inside the row");
    expect(thumb.x - row.x > layout.rowSmallText(), "a letter before it");
    expect(layout.nameRight(row) - layout.nameLeft(row) > 12.0f * layout.rowText(),
           "some two dozen letters of a name");
    input.rowText = 30.0f;
    const ui::SplitLayout larger{input};
    expect(near(larger.pitch(), 50.0f) && larger.rowsInView() == 14, "a theme's larger text");
    input = drawn();
    input.width = 840.0f;
    input.height = 700.0f;
    const ui::SplitLayout narrow{input};
    expect(near(narrow.rowText(), 18.6f), "smaller with all the rest where the window has no room");
}

void aFingerGetsWiderRows() {
    ui::SplitLayout::Input input = drawn();
    input.touching = true;
    const ui::SplitLayout layout{input};
    expect(near(layout.pitch(), 50.0f) && layout.rowsInView() == 14, "fewer, further apart");
}

void aTallWindowPutsThePageOver() {
    ui::SplitLayout::Input input = drawn();
    input.width = 800.0f;
    input.height = 1280.0f;
    const ui::SplitLayout layout{input};
    expect(layout.tall() && near(layout.panel().width, 800.0f), "the list as wide as the window");
    expect(layout.panel().y > layout.versionsTop() && layout.rowsInView() >= 9,
           "under the page, with room for nine names");
    input.width = 540.0f;
    input.height = 1200.0f;
    const ui::SplitLayout phone{input};
    const std::vector<ui::Rect> boxes = phone.stats(4);
    expect(near(boxes[0].x, boxes[2].x) && boxes[2].y > boxes[0].bottom(),
           "a phone's boxes stand two by two");
    expect(boxes[3].bottom() < phone.versionsLabelY(), "over the versions");
}

void aScrollKeepsTheNameInView() {
    const ui::SplitLayout layout{drawn()};
    expect(near(layout.keepInView(0, 100, 0.0f), 0.0f), "the first at the top");
    expect(near(layout.keepInView(16, 100, 0.0f), 1.0f), "the last whole row with one after it");
    expect(near(layout.keepInView(10, 100, 5.0f), 5.0f), "one in view moves nothing");
    expect(near(layout.keepInView(99, 100, 0.0f), layout.mostScroll(100)), "the end at the end");
    expect(near(layout.mostScroll(5), 0.0f), "a short list does not scroll");
    const ui::Rect third = layout.row(2, 0.0f);
    expect(layout.rowAt(100, third.centreX(), third.centreY(), 0.0f) == 2U &&
               layout.rowAt(100, third.centreX(), third.centreY(), 10.0f) == 12U &&
               !layout.rowAt(2, third.centreX(), third.centreY(), 0.0f),
           "the name under a point");
}

} // namespace

int main() try {
    thePageStandsBesideTheListAsDrawn();
    aLargerWindowScalesIt();
    aRowFollowsItsText();
    aFingerGetsWiderRows();
    aTallWindowPutsThePageOver();
    aScrollKeepsTheNameInView();
    std::printf("split layout: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
