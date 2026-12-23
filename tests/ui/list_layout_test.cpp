// Home's list with details, and the icon scale the layouts share.
#include "list_layout.hpp"

#include <cstdio>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::test::expect;
using opensu::test::near;
using opensu::ui::ListInput;
using opensu::ui::ListLayout;
using opensu::ui::Rect;

void iconScales() {
    near(opensu::ui::iconScale(9), 1.34, "level 9 is 1.34");
    near(opensu::ui::iconScale(10), 1.45, "level 10 is 1.45");
    near(opensu::ui::iconScale(1), 0.67, "level 1 floors at 0.67");
    near(opensu::ui::iconScale(20), 2.55, "level 20 caps at 2.55");
    near(opensu::ui::iconScale(0), 0.67, "a level under 1 reads as 1");
    near(opensu::ui::iconScale(99), 2.55, "a level over 20 reads as 20");
    near(opensu::ui::relativeIconScale(9), 1.0, "the default level is the unscaled size");
    near(opensu::ui::relativeIconScale(20), 2.55 / 1.34, "level 20 is 1.9 times it");
    near(opensu::ui::relativeIconScale(1), 0.67 / 1.34, "level 1 is half of it");
}

void listRowsStayInTheBandBesideTheirPane() {
    ListInput input{.width = 1280.0f,
                    .height = 800.0f,
                    .count = 200,
                    .focus = 0.0f,
                    .iconLevel = opensu::ui::defaultIconLevel,
                    .dp = 1.0f,
                    .topInset = 70.0f,
                    .bottomInset = 90.0f,
                    .leftInset = 0.0f,
                    .rightInset = 0.0f};
    const ListLayout top{input};
    expect(top.first() == 0 && !top.rects().empty(), "at the top the first row is placed");
    expect(top.rects().front().y >= 70.0f, "under the top bar");
    expect(top.details().x > top.rects().front().right(), "the pane stands right of the rows");
    expect(top.column().bottom() <= 800.0f - 90.0f, "the column ends above the bottom chrome");
    expect(top.rects().size() < 40, "a long list places only the rows near the band");
    input.focus = 120.0f;
    const ListLayout deep{input};
    const Rect& focused = deep.rects()[120 - deep.first()];
    expect(focused.y > 70.0f && focused.bottom() < 800.0f - 90.0f,
           "deep in the list the focused row stays in the band");
    const auto pressed = deep.rowAt(focused.x + 1.0f, focused.centreY());
    expect(pressed && *pressed == 120, "a point on a row finds its tile");
    expect(!deep.rowAt(focused.x + 1.0f, focused.bottom() + 1.0f) &&
               !deep.rowAt(deep.details().x + 1.0f, focused.centreY()),
           "the gap under it and the pane find none");
    input.focus = 199.0f;
    const ListLayout end{input};
    expect(end.rects().back().bottom() <= 800.0f - 90.0f + 0.5f,
           "the last row rests on the band's bottom, not past it");
    near(ListLayout::artOf(Rect{10.0f, 20.0f, 300.0f, 64.0f}).width, 64.0f,
         "a row's art is a square of its height");
}

} // namespace

int main() try {
    listRowsStayInTheBandBesideTheirPane();
    iconScales();
    std::printf("list_layout: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
