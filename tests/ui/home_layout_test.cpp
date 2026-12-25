// HomeLayout against iiSU's grid numbers (docs/reference/iisu/home-grid.md §1).
#include "home_layout.hpp"

#include <cstdio>
#include <utility>
#include <vector>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::test::expect;
using opensu::test::fail;
using opensu::test::near;
using opensu::ui::HomeLayout;
using opensu::ui::HomeLayoutInput;
using opensu::ui::ScrollMode;

/// A 1280 x 800 window at 1.5 px per dp with a 60 px top bar and 40 px prompt row.
HomeLayoutInput window(std::size_t items, ScrollMode mode) {
    return HomeLayoutInput{.width = 1280.0f,
                           .height = 800.0f,
                           .dp = 1.5f,
                           .items = items,
                           .mode = mode,
                           .topInset = 60.0f,
                           .bottomInset = 40.0f};
}

void safeInsets() {
    const HomeLayout plain{window(12, ScrollMode::Flow)};
    HomeLayoutInput inset = window(12, ScrollMode::Flow);
    inset.leftInset = 135.0f;
    inset.rightInset = 49.0f;
    const HomeLayout safe{inset};
    near(safe.canvasRect(0, 0.0f).x, plain.canvasRect(0, 0.0f).x + 135.0f,
         "the first column rests past the left safe inset");
    near(safe.viewportWidth(), plain.viewportWidth() - 135.0f - 49.0f,
         "the viewport gives up both side insets");
}

void tallScreen() {
    HomeLayoutInput tall = window(24, ScrollMode::Flow);
    tall.width = 800.0f;
    tall.height = 1280.0f;
    const HomeLayout layout{tall};
    expect(layout.cellWidth() * 2.0f < layout.viewportWidth(),
           "a tall screen's cells are sized from its width, more than one across");
    expect(layout.rows() > 3, "a tall screen fills its height with more rows");
    const HomeLayout wide{window(24, ScrollMode::Flow)};
    expect(wide.rows() == 3, "a wide screen keeps its rows");
}

void defaultViewport() {
    const HomeLayout layout{window(12, ScrollMode::Flow)};
    expect(layout.rows() == 3, "the default viewport has 3 rows");
    expect(layout.slotCount() == 12, "the grid holds its items and no empty slots");
    expect(layout.columns() == 4, "12 slots in 3 rows make 4 columns");
    const HomeLayout empty{window(0, ScrollMode::Flow)};
    expect(empty.slotCount() == 1, "an empty grid keeps one cell for focus");
    near(layout.cellWidth(), layout.cellHeight(), "cells are square");
    expect(HomeLayout::clampRows(0) == 1, "rows are at least 1");
    expect(HomeLayout::clampRows(9) == 6, "rows are at most 6");
    expect(HomeLayout::clampColumns(0) == 1, "horizontal columns are at least 1");
}

void iconSizeScalesTheCells() {
    for (const ScrollMode mode : {ScrollMode::Flow, ScrollMode::Paged}) {
        HomeLayoutInput input = window(60, mode);
        const HomeLayout base{input};
        input.iconLevel = opensu::ui::defaultIconLevel;
        const HomeLayout same{input};
        expect(same.rows() == base.rows() && same.cellWidth() == base.cellWidth(),
               "the default level is the unscaled grid");
        expect(base.rows() == 3, "which has 3 rows");

        float lastCell = 0.0f;
        int lastRows = 7;
        for (int level = opensu::ui::minIconLevel; level <= opensu::ui::maxIconLevel; ++level) {
            input.iconLevel = level;
            const HomeLayout layout{input};
            near(layout.cellWidth(), layout.cellHeight(), "cells stay square");
            expect(layout.cellWidth() >= lastCell, "a larger level never shrinks the cell");
            expect(layout.rows() <= lastRows, "nor adds rows");
            expect(layout.rows() >= 1 && layout.rows() <= 6, "rows stay within 1 to 6");
            const float used = static_cast<float>(layout.rows()) * layout.cellHeight() +
                               static_cast<float>(layout.rows() - 1) * layout.gap();
            expect(used <= 800.0f - 60.0f - 40.0f, "the rows fit between the bars");
            lastCell = layout.cellWidth();
            lastRows = layout.rows();
        }
        if (mode == ScrollMode::Flow) {
            input.iconLevel = 1;
            const HomeLayout small{input};
            input.iconLevel = 20;
            const HomeLayout large{input};
            near(small.cellHeight() / base.cellHeight(), opensu::ui::relativeIconScale(1),
                 "level 1 scales the cell by iiSU's factor");
            near(large.cellHeight() / base.cellHeight(), opensu::ui::relativeIconScale(20),
                 "and level 20 likewise");
            expect(small.rows() > base.rows() && large.rows() == 1,
                   "the smallest fits more rows than the default, the largest one");
        }
    }
}

void iconSizeKeepsHitTestsAndWindowsConsistent() {
    for (const int level : {1, 5, 14, 20}) {
        HomeLayoutInput input = window(80, ScrollMode::Flow);
        input.iconLevel = level;
        const HomeLayout layout{input};
        const opensu::ui::SlotRange seen = layout.visibleSlots(0.0f, 1280.0f);
        expect(seen.size() > 0, "some slots are in view");
        for (std::size_t slot = seen.first; slot < seen.last; ++slot) {
            const opensu::ui::Rect rect = layout.canvasRect(slot, 0.0f);
            const auto hit = layout.slotAt(0.0f, rect.centreX(), rect.centreY());
            expect(hit && *hit == slot, "the slot under a cell's centre is that slot");
        }
        const auto rows = static_cast<std::size_t>(layout.rows());
        const opensu::ui::GridCell cell = layout.cellOf(rows + 1);
        expect(static_cast<std::size_t>(cell.left) == (rows + 1) / rows &&
                   static_cast<std::size_t>(cell.top) == (rows + 1) % rows,
               "slots still fill column-major at the new rows");
    }
}

void categoryLevel() {
    HomeLayoutInput input = window(5, ScrollMode::Flow);
    const HomeLayout layout{input};
    expect(layout.slotCount() == 5, "the category level holds its five consoles and no slots");
    expect(layout.rows() == 1 && layout.columns() == 5,
           "five items that fit across the screen take one row of 5, not 3 rows of 2");
    input.mode = ScrollMode::Paged;
    const HomeLayout paged{input};
    expect(paged.slotCount() == 5 && paged.pageCount() == 1, "one page of items has no pill");
    input.items = 0;
    expect(HomeLayout{input}.slotCount() == 1, "an empty grid keeps one cell for focus");
}

void gapRule() {
    near(HomeLayout::gapForCell(50.0f, 1.0f), 10.0f, "a small cell takes the 10 dp minimum gap");
    near(HomeLayout::gapForCell(100.0f, 1.0f), 12.0f, "the gap is 12% of the cell");
    near(HomeLayout::gapForCell(200.0f, 1.0f), 24.0f, "the gap is 12% of the cell");
    near(HomeLayout::gapForCell(300.0f, 1.0f), 32.0f, "a large cell takes the 32 dp maximum gap");
    near(HomeLayout::gapForCell(150.0f, 3.0f), 30.0f, "a dense screen's least gap is 10 dp too");
}

/// The same screen with three times the pixels in it is laid out the same, three times as large.
void denseScreen() {
    for (const int rows : {1, 2, 3, 6}) {
        HomeLayoutInput input = window(40, ScrollMode::Flow);
        input.width = 909.0f;
        input.height = 421.0f;
        input.dp = 1.0f;
        input.rows = rows;
        const HomeLayout plain{input};
        input.width *= 3.0f;
        input.height *= 3.0f;
        input.topInset *= 3.0f;
        input.bottomInset *= 3.0f;
        input.dp = 3.0f;
        const HomeLayout dense{input};
        expect(dense.rows() == plain.rows(), "as many rows");
        near(dense.gap(), 3.0f * plain.gap(), "the gap", 0.05);
        near(dense.cellWidth(), 3.0f * plain.cellWidth(), "the cells", 0.05);
        near(dense.canvasRect(0, 0.0f).y, 3.0f * plain.canvasRect(0, 0.0f).y, "the padding", 0.05);
    }
}

void flowMetrics() {
    const HomeLayout layout{window(48, ScrollMode::Flow)};
    // Hand-computed from hx2.g: inset 12, padding 12.8, content 674.4, gap from 15 refined twice.
    near(layout.viewportX(), 12.0f, "the flow inset is 8 dp");
    near(layout.gap(), 24.91392f, "gap after two refinements");
    near(layout.cellHeight(), 208.19072f, "cell height");
    near(layout.paddingTop(), 72.8f, "top padding is base padding plus the top inset");
    near(layout.paddingLeft(), 0.0f, "flow starts at the viewport inset");
    near(layout.contentRect(layout.slotCount() - 1).right() - layout.maxScroll(),
         layout.viewportWidth(), "flow scrolls until the last column reaches the right edge", 1e-2);
    near(HomeLayout{window(4, ScrollMode::Flow)}.maxScroll(), 0.0f,
         "columns that fit do not scroll");
}

void columnMajor() {
    const HomeLayout layout{window(12, ScrollMode::Flow)};
    const auto cell = [&layout](std::size_t index, int column, int row) {
        const opensu::ui::GridCell got = layout.cellOf(index);
        return got.left == column && got.top == row && got.page == 0;
    };
    expect(cell(0, 0, 0) && cell(1, 0, 1) && cell(2, 0, 2) && cell(3, 1, 0) && cell(11, 3, 2),
           "items fill top to bottom, then the next column");
    const float pitch = layout.cellWidth() + layout.gap();
    near(layout.contentRect(3).x - layout.contentRect(0).x, pitch,
         "next column is one pitch right");
    near(layout.contentRect(1).y - layout.contentRect(0).y, layout.cellHeight() + layout.gap(),
         "next row is one pitch down");
}

void flowScrollKeepsFocusVisible() {
    const HomeLayout layout{window(39, ScrollMode::Flow)};
    const float viewport = layout.viewportWidth();
    float target = 0.0f;
    const auto visible = [&](std::size_t index) {
        const opensu::ui::Rect rect = layout.contentRect(index);
        return rect.x >= target - 0.01f && rect.right() <= target + viewport + 0.01f;
    };
    for (std::size_t column = 1; column < 13; ++column) {
        target = layout.scrollTarget({column * 3, target, 1});
        expect(visible(column * 3), "moving right keeps the focused column in view");
        expect(target >= 0.0f && target <= layout.maxScroll(), "target stays in range");
    }
    for (std::size_t column = 12; column-- > 0;) {
        target = layout.scrollTarget({column * 3, target, -1});
        expect(visible(column * 3), "moving left keeps the focused column in view");
    }
    near(target, 0.0f, "the first column scrolls back to the start");
    // A step right from the start leads by clamp(1.85 pitch, 0.12 vp, 0.32 vp) before moving.
    expect(layout.scrollTarget({3, 0.0f, 1}) == 0.0f, "the second column needs no scroll");
}

void paged() {
    const HomeLayout layout{window(37, ScrollMode::Paged)};
    expect(layout.columns() == 5, "Pages sizes this window to 5 columns");
    expect(layout.pageCount() == 3, "37 items in 15-slot pages take 3 pages");
    expect(layout.slotCount() == 37, "the last page holds only its items");
    expect(HomeLayout{window(61, ScrollMode::Paged)}.pageCount() == 5,
           "61 items need a fifth page");
    expect(layout.pageOf(14) == 0 && layout.pageOf(15) == 1 && layout.pageOf(36) == 2,
           "items fill page by page");
    expect(layout.cellOf(15).left == 0 && layout.cellOf(15).top == 0,
           "a page starts at its own first column");
    near(layout.viewportX(), 0.0f, "Paged has no flow inset");
    const float pageGap = 36.0f * 1.5f;
    const float pageWidth = 5.0f * layout.cellWidth() + 4.0f * layout.gap();
    near(layout.pageStride(), pageWidth + pageGap, "page stride is a page plus the 36 dp gap");
    near(layout.pageSidePadding(), (1280.0f - pageWidth) * 0.5f, "a page that fits is centred");
    // The next page's first column peeks in from the right edge.
    const float peekX = layout.canvasRect(15, layout.pageScroll(0)).x;
    near(peekX, 1280.0f - (layout.pageSidePadding() - pageGap), "next page peeks past the gap");
    near(layout.canvasRect(15, layout.pageScroll(1)).x, layout.pageSidePadding(),
         "page 1 sits where page 0 did");
}

void pagedShrink() {
    // Tall enough that height alone would make cells too wide for the page.
    const HomeLayout layout{HomeLayoutInput{
        .width = 1000.0f, .height = 1200.0f, .dp = 2.0f, .items = 20, .mode = ScrollMode::Paged}};
    expect(layout.columns() == 3, "a page has at least 3 columns");
    const float pageWidth = 3.0f * layout.cellWidth() + 2.0f * layout.gap();
    const float peek = layout.pageSidePadding() - 72.0f;
    expect(peek > 0.0f && peek <= 12.0f + 1e-3f, "shrunk cells leave at most the 6 dp peek");
    near(pageWidth + 2.0f * (peek + 72.0f), 1000.0f,
         "a page, both gaps and both peeks fill the width");
}

void largerScreen() {
    // 3840 x 2160 at 2.5 per dp: 1536 x 864 dp.
    HomeLayoutInput big = window(60, ScrollMode::Flow);
    big.width = 3840.0f;
    big.height = 2160.0f;
    big.dp = 2.5f;
    big.topInset = 150.0f;
    big.bottomInset = 100.0f;
    const HomeLayout layout{big};
    expect(layout.rows() == 4, "a 1536 x 864 dp screen takes a fourth row");
    expect(layout.cellHeight() <= 220.0f * 2.5f, "and no cell passes 220 dp");
    big.page = opensu::ui::SetPage{.columns = 4, .aspect = 1.5f};
    big.mode = ScrollMode::Paged;
    const HomeLayout channels{big};
    expect(channels.rows() == 3 && channels.columns() >= 4, "a set page keeps its rows");
    big.width = 1920.0f;
    big.height = 1080.0f;
    big.dp = 1.0f;
    big.topInset = 75.0f;
    big.bottomInset = 70.0f;
    const HomeLayout wide{big};
    expect(wide.rows() == 4, "1920 x 1080 dp takes a fourth row rather than larger cells");
    for (const auto& [across, tall] :
         {std::pair{1280.0f, 720.0f}, std::pair{1280.0f, 800.0f}, std::pair{1920.0f, 1080.0f},
          std::pair{2560.0f, 1080.0f}, std::pair{1024.0f, 768.0f}}) {
        big.width = across;
        big.height = tall;
        const HomeLayout page{big};
        const float used = static_cast<float>(page.columns()) * (page.cellWidth() + page.gap());
        const float left = page.pageSidePadding();
        expect(left < 0.12f * across && used + (2.0f * left) > across,
               "the columns reach from arrow to arrow on any screen");
        const float shape = page.cellWidth() / page.cellHeight();
        expect(shape > 1.5f * 0.84f && shape < 1.5f * 1.21f, "in cells near the theme's shape");
    }
    big.width = 1920.0f;
    big.height = 1080.0f;
    HomeLayoutInput phone = big;
    phone.leftInset = 90.0f;
    const HomeLayout held{phone};
    const opensu::ui::PageArrows arrows = held.pageArrows(1);
    expect(arrows.previous && arrows.previous->x >= 90.0f &&
               arrows.previous->right() < held.canvasRect(0, 0.0f).x,
           "the left arrow stands between a phone's camera and the page");
    big.iconLevel = 20;
    const HomeLayout larger{big};
    expect(larger.cellWidth() > wide.cellWidth() && larger.columns() < wide.columns(),
           "a larger icon size makes a set page's cells larger and fewer");
    big.iconLevel = 1;
    const HomeLayout smaller{big};
    expect(smaller.cellWidth() < wide.cellWidth() &&
               smaller.columns() * smaller.rows() > wide.columns() * wide.rows(),
           "a smaller one puts more on the page");
}

void columnGrowth() {
    expect(HomeLayout::pageColumns({1280.0f, 664.0f, 3, 23.0f, 54.0f, 9.0f}) == 5,
           "1280 px with 206 px cells fits 5 columns");
    expect(HomeLayout::pageColumns({3000.0f, 664.0f, 3, 23.0f, 54.0f, 9.0f}) == 13,
           "growth is unlimited without bottom navigation");
    expect(HomeLayout::pageColumns({400.0f, 800.0f, 3, 10.0f, 36.0f, 6.0f}) == 3,
           "never fewer than 3 columns");
}

void pill() {
    expect(HomeLayout{window(37, ScrollMode::Flow)}.pagePill(0).dots.empty(), "no pill in Flow");
    const opensu::ui::PagePill pill = HomeLayout{window(60, ScrollMode::Paged)}.pagePill(1);
    // 800 / 1.5 = 533 dp short side, so not compact: 25 dp tall, 9 dp padding, 10 dp slots.
    near(pill.body.height, 37.5f, "pill is 25 dp tall");
    near(pill.body.width, 111.75f, "pill hugs four dots");
    near(pill.body.x, (1280.0f - 111.75f) * 0.5f, "pill is centred");
    near(pill.body.y, 51.0f, "pill sits 34 dp from the top");
    expect(pill.dots.size() == 4, "one dot per page");
    near(pill.dots[0].x, 605.125f, "first dot centre");
    near(pill.dots[1].x - pill.dots[0].x, 23.25f, "dots are a 10 dp slot plus 5.5 dp apart");
    expect(!pill.dots[0].active && pill.dots[1].active, "the current page's dot is active");
    near(pill.dots[1].radius, 3.1f * 1.5f, "active dot radius 3.1 dp");
    near(pill.dots[0].radius, 2.7f * 1.5f, "inactive dot radius 2.7 dp");
    near(pill.haloRadius, 5.0f * 1.5f, "halo radius 5 dp");

    // 480 dp short side: compactness 0.25, scale 0.96.
    const opensu::ui::PagePill compact = HomeLayout{
        HomeLayoutInput{
            .width = 853.0f,
            .height = 480.0f,
            .dp = 1.0f,
            .items = 60,
            .mode = ScrollMode::Paged}}.pagePill(0);
    near(compact.body.height, 24.0f, "compact pill shrinks by the scale");
    near(compact.body.y, 31.25f, "compact pill moves up by 11 dp x compactness");
}

void referenceCapture() {
    // iiSU in the emulator at 1920 x 1080, 2.25 px/dp, 853 x 456 dp after the status bar; grid
    // insets are TopBarMetrics' 69.29 and 68.94 dp. Edges measured from the captures, +-1.5 px.
    const auto at = [](ScrollMode mode, std::size_t items) {
        return HomeLayout{HomeLayoutInput{.width = 1920.0f,
                                          .height = 1080.0f,
                                          .dp = 2.25f,
                                          .items = items,
                                          .mode = mode,
                                          .topInset = 69.29424f * 2.25f,
                                          .bottomInset = 68.93672f * 2.25f}};
    };
    // Enough items for 3 rows, and for 4 pages of 7 x 3.
    const HomeLayout standard = at(ScrollMode::Flow, 48);
    near(standard.canvasRect(0, 0.0f).x, 18.0f, "Standard: first column at x 18", 1.5);
    near(standard.canvasRect(0, 0.0f).y, 173.5f, "Standard: first row at y 173.5", 1.5);
    near(standard.cellWidth(), 226.0f, "Standard: 226 px cells", 1.5);
    near(standard.cellWidth() + standard.gap(), 253.7f, "Standard: 253.7 px pitch", 1.5);
    const HomeLayout pages = at(ScrollMode::Paged, 84);
    expect(pages.columns() == 7, "Pages: 7 columns a page");
    expect(pages.pageCount() == 4, "Pages: 4 pages");
    near(pages.canvasRect(0, 0.0f).x, 94.5f, "Pages: page starts at x 94.5", 1.5);
    near(pages.canvasRect(0, 0.0f).y, 173.5f, "Pages: first row at y 173.5", 1.5);
    near(pages.cellWidth(), 223.5f, "Pages: 223.5 px cells", 1.5);
    near(pages.cellWidth() + pages.gap(), 251.0f, "Pages: 251 px pitch", 1.5);
}

void arrows() {
    expect(!HomeLayout{window(37, ScrollMode::Flow)}.pageArrows(0).next, "no arrows in Flow");
    constexpr float dp = 1.5f;
    const HomeLayout layout{HomeLayoutInput{
        .width = 1920.0f, .height = 1080.0f, .dp = dp, .items = 84, .mode = ScrollMode::Paged}};
    const opensu::ui::PageArrows first = layout.pageArrows(0);
    expect(!first.previous, "the first page only points on");
    if (!first.next) {
        fail("the first page only points on");
    }
    near(first.next->x, 1920.0f - ((16.0f + 44.0f) * dp), "next arrow, 16 dp from its edge");
    near(first.next->centreY(), 540.0f, "arrows are vertically centred");
    near(first.next->width, 44.0f * dp, "arrow width is capped at 44 dp");
    near(first.next->height, 1.52f * 44.0f * dp, "arrow height is 1.52 x width");
    const opensu::ui::PageArrows middle = layout.pageArrows(1);
    if (!middle.previous || !middle.next) {
        fail("a middle page points both ways");
    }
    near(middle.previous->x, 16.0f * dp, "previous arrow, as far from the left edge");
    const opensu::ui::PageArrows last = layout.pageArrows(layout.pageCount() - 1);
    expect(last.previous && !last.next, "the last page only points back");
}

void slotsUnderThePointer() {
    const HomeLayout layout{window(37, ScrollMode::Flow)};
    const float scroll = 0.0f;
    const opensu::ui::Rect first = layout.canvasRect(0, scroll);
    const auto hit = layout.slotAt(scroll, first.centreX(), first.centreY());
    expect(hit && *hit == 0, "a cell's centre hits it");
    const opensu::ui::Rect third = layout.canvasRect(2, scroll);
    const auto lower = layout.slotAt(scroll, third.x + 1.0f, third.bottom() - 1.0f);
    expect(lower && *lower == 2, "so does its corner");
    expect(!layout.slotAt(scroll, first.right() + layout.gap() * 0.5f, first.centreY()),
           "the gap between cells hits none");
    expect(!layout.slotAt(scroll, first.x - 1.0f, first.centreY()), "nor does the margin");
    // Scrolled until it is on the canvas.
    const float lastScroll = layout.canvasRect(36, scroll).x - 200.0f;
    const opensu::ui::Rect last = layout.canvasRect(36, lastScroll);
    const auto end = layout.slotAt(lastScroll, last.centreX(), last.centreY());
    expect(end && *end == 36, "the last slot is hit once scrolled to");
    expect(
        !layout.slotAt(lastScroll, last.right() + layout.gap() + last.width * 0.5f, last.centreY()),
        "past the last item there is no slot");
    const opensu::ui::Rect scrolled = layout.canvasRect(0, 100.0f);
    const auto moved = layout.slotAt(100.0f, scrolled.centreX(), scrolled.centreY());
    expect(moved && *moved == 0, "the scroll offset moves the cells");
}

void pagesUnderThePointer() {
    const HomeLayout layout{window(37, ScrollMode::Paged)};
    const opensu::ui::PageArrows arrows = layout.pageArrows(1);
    if (!arrows.previous || !arrows.next) {
        fail("a middle page has both arrows");
    }
    const auto previous = layout.pageAt(1, arrows.previous->centreX(), arrows.previous->centreY());
    const auto next = layout.pageAt(1, arrows.next->centreX(), arrows.next->centreY());
    expect(previous && *previous == 0, "the left arrow goes back a page");
    expect(next && *next == 2, "the right arrow goes on");
    expect(!layout.pageAt(0, arrows.previous->centreX(), arrows.previous->centreY()),
           "the first page has no left arrow");
    const opensu::ui::PagePill pill = layout.pagePill(1);
    for (std::size_t i = 0; i < pill.dots.size(); ++i) {
        const auto dot = layout.pageAt(1, pill.dots[i].x, pill.dots[i].y);
        expect(dot && *dot == static_cast<int>(i), "a dot goes to its page");
    }
    expect(!layout.pageAt(1, pill.body.x - 5.0f, pill.body.centreY()), "outside the pill is none");
    expect(!HomeLayout{window(37, ScrollMode::Flow)}.pageAt(0, 640.0f, 40.0f),
           "Flow has no page controls");
}

void slotOnPage() {
    const HomeLayout layout{window(37, ScrollMode::Paged)};
    expect(layout.slotOnPage(1, 1, false) == 15 + 1, "the first column's slot in the row");
    expect(layout.slotOnPage(1, 1, true) == 15 + 4 * 3 + 1, "the last column's slot in the row");
    expect(layout.slotOnPage(2, 0, false) == 30, "page 2 starts at slot 30");
}

/// The window with a theme's page: three rows of cells half again as wide as tall, filled by rows.
HomeLayoutInput setPage(std::size_t items) {
    HomeLayoutInput input = window(items, ScrollMode::Paged);
    input.page = opensu::ui::SetPage{.columns = 4, .aspect = 1.5f, .rowMajor = true};
    return input;
}

void aSetPage() {
    const HomeLayout layout{setPage(30)};
    expect(layout.setPage() && layout.columns() == 4 && layout.rows() == 3,
           "the page is the columns and rows asked for");
    expect(layout.cellWidth() >= layout.cellHeight() * 1.5f * 0.85f &&
               layout.cellWidth() <= layout.cellHeight() * 1.5f * 1.2f,
           "cells are about the shape asked for");
    expect(layout.pageCount() == 3 && layout.slotCount() == 30, "30 items take three pages of 12");
    const opensu::ui::Rect first = layout.canvasRect(0, 0.0f);
    const opensu::ui::Rect last = layout.canvasRect(11, 0.0f);
    near(first.x, 1280.0f - last.right(), "the page is centred");
    const opensu::ui::PageArrows arrows = layout.pageArrows(1);
    expect(arrows.previous && arrows.next && first.x > arrows.previous->right() &&
               last.right() < arrows.next->x,
           "and stands clear of both arrows");
    expect(last.bottom() <= 800.0f - 40.0f && first.y >= 60.0f, "between the top and bottom bars");
    const opensu::ui::Rect pill = layout.pagePill(1).body;
    expect(pill.y > last.bottom() && pill.bottom() < 800.0f - 40.0f,
           "its page pill stands under it, above the bottom bar");
    near(pill.centreX(), 640.0f, "centred");
    expect(layout.cellOf(1).left == 1 && layout.cellOf(1).top == 0 && layout.cellOf(4).left == 0 &&
               layout.cellOf(4).top == 1,
           "it fills row by row");
    expect(layout.pageOf(11) == 0 && layout.pageOf(12) == 1 && layout.cellOf(12).left == 0,
           "and page by page");
    near(layout.pageStride(), 1280.0f, "a turn moves a whole screen, so no other page shows");
    near(layout.canvasRect(12, layout.pageScroll(1)).x, first.x, "page 1 sits where page 0 did");
    near(layout.maxScroll(), layout.pageScroll(2), "the furthest scroll shows the last page");

    HomeLayoutInput byColumns = setPage(30);
    byColumns.page = opensu::ui::SetPage{.columns = 4, .aspect = 1.5f, .rowMajor = false};
    const HomeLayout columns{byColumns};
    expect(columns.cellOf(1).left == 0 && columns.cellOf(1).top == 1 && columns.cellOf(3).left == 1,
           "a page may fill column by column instead");

    HomeLayoutInput scaled = setPage(30);
    scaled.iconLevel = opensu::ui::maxIconLevel;
    expect(HomeLayout{scaled}.cellWidth() > layout.cellWidth(),
           "the icon size scales a set page's cells");
}

void aSetPageOnATallScreen() {
    HomeLayoutInput tall = setPage(40);
    tall.width = 800.0f;
    tall.height = 1280.0f;
    const HomeLayout layout{tall};
    expect(layout.columns() == 3, "a tall screen takes the lesser of columns and rows across");
    expect(layout.rows() > 3, "and as many rows as fit");
    near(layout.cellWidth(), layout.cellHeight() * 1.5f, "in the same shape");
    const opensu::ui::Rect last =
        layout.canvasRect(layout.slotOnPage(0, layout.rows() - 1, true), 0.0f);
    expect(last.bottom() <= 1280.0f - 40.0f && last.right() < 800.0f, "the page fits the screen");
}

void aSetPagesWindowAndWells() {
    const HomeLayout layout{setPage(30)};
    const float scroll = layout.pageScroll(1);
    const opensu::ui::SlotRange seen = layout.visibleSlots(scroll, 1280.0f);
    expect(seen.first == 12 && seen.last == 24, "a page at rest shows its own slots");
    const opensu::ui::SlotRange turning = layout.visibleSlots(scroll + 640.0f, 1280.0f);
    expect(turning.first == 12 && turning.last == 30, "half way through a turn, both pages");
    for (std::size_t slot = 0; slot < layout.slotCount(); ++slot) {
        const opensu::ui::Rect rect = layout.canvasRect(slot, scroll);
        expect(!(rect.right() > 0.0f && rect.x < 1280.0f) || seen.contains(slot),
               "every slot on the canvas is in the range");
        const float own = layout.pageScroll(layout.pageOf(slot));
        const opensu::ui::Rect rest = layout.canvasRect(slot, own);
        const auto hit = layout.slotAt(own, rest.centreX(), rest.centreY());
        expect(hit && *hit == slot, "hit-testing finds each slot on its page");
    }
    expect(layout.emptyCells(layout.pageScroll(0)).size() == 6 &&
               layout.emptyCells(layout.pageScroll(2)).size() == 6,
           "the last page's six empty cells are its wells");
    const opensu::ui::Rect well = layout.emptyCells(layout.pageScroll(2)).front();
    const opensu::ui::Rect under = layout.canvasRect(26, layout.pageScroll(2));
    near(well.x, under.x, "the first well follows the last item, a row down");
    near(well.y, under.y + layout.cellHeight() + layout.gap(), "in the next row");
    expect(HomeLayout{setPage(24)}.emptyCells(0.0f).empty(), "a full last page has none");
    const HomeLayout empty{setPage(0)};
    const std::vector<opensu::ui::Rect> wells = empty.emptyCells(0.0f);
    expect(wells.size() == 12, "a page of no items is all wells");
    near(wells.front().x, empty.canvasRect(0, 0.0f).x, "from its first cell on");
    expect(HomeLayout{window(30, ScrollMode::Paged)}.emptyCells(0.0f).empty(),
           "iiSU's page has no wells");
}

void slotOnASetPage() {
    const HomeLayout layout{setPage(30)};
    expect(layout.slotOnPage(1, 1, false) == 16 && layout.slotOnPage(1, 1, true) == 19,
           "the row's first and last slots");
    expect(layout.slotOnPage(2, 0, true) == 27, "the last slot of a full row on the last page");
    expect(layout.slotOnPage(2, 1, false) == 28 && layout.slotOnPage(2, 1, true) == 29,
           "a short row ends at its last item");
    expect(layout.slotOnPage(2, 2, false) == 28 && layout.slotOnPage(2, 2, true) == 29,
           "a row with none gives the page's last row");
}

void visibleWindowIsSmallWhateverTheLibrary() {
    for (const ScrollMode mode : {ScrollMode::Flow, ScrollMode::Paged}) {
        const HomeLayout layout{window(5000, mode)};
        const float scroll = mode == ScrollMode::Flow ? layout.maxScroll() * 0.5f
                                                      : layout.pageScroll(layout.pageCount() / 2);
        const opensu::ui::SlotRange seen = layout.visibleSlots(scroll, 1280.0f);
        expect(seen.size() > 0 && seen.size() < 60, "a 5000-item grid shows a screenful");
        for (std::size_t slot = 0; slot < layout.slotCount(); slot += 7) {
            const opensu::ui::Rect rect = layout.canvasRect(slot, scroll);
            const bool onCanvas = rect.right() > 0.0f && rect.x < 1280.0f;
            expect(onCanvas == seen.contains(slot), "the range is exactly the slots on the canvas");
        }
        const opensu::ui::SlotRange wide = layout.visibleSlots(scroll, 1280.0f, 640.0f);
        expect(wide.first <= seen.first && wide.last >= seen.last && wide.size() < 120,
               "a margin widens it by a bounded amount");
        const opensu::ui::Rect middle = layout.canvasRect(seen.first, scroll);
        const auto hit = layout.slotAt(scroll, middle.centreX(), middle.centreY());
        expect(hit && *hit == seen.first, "hit-testing finds a visible slot");
    }
    const HomeLayout empty{window(0, ScrollMode::Flow)};
    expect(empty.visibleSlots(0.0f, 1280.0f).size() == 1, "an empty grid shows its one cell");
}

} // namespace

void scrollTrackSitsUnderTheRows() {
    const HomeLayout flow{window(60, ScrollMode::Flow)};
    const opensu::ui::Rect track = flow.scrollTrack();
    const float foot = flow.rowTop(flow.rows() - 1) + flow.cellHeight();
    expect(track.width == flow.viewportWidth() && track.x == flow.viewportX() && track.y > foot &&
               track.bottom() < foot + flow.gap(),
           "Flow's bar runs across the viewport within a row gap under the last row");
    expect(HomeLayout{window(60, ScrollMode::Paged)}.scrollTrack().width == 0.0f,
           "Paged has its pill, not a bar");
}

void denseFillsTheBand() {
    const HomeLayout standard{window(60, ScrollMode::Flow)};
    HomeLayoutInput input = window(60, ScrollMode::Flow);
    input.dense = opensu::ui::denseCells;
    const HomeLayout dense{input};
    expect(dense.rows() > standard.rows(), "dense lays out more rows than the standard strip");
    expect(dense.cellHeight() < standard.cellHeight(), "with smaller tiles");
    const float rows = static_cast<float>(dense.rows());
    const float grid = (rows * dense.cellHeight()) + ((rows - 1.0f) * dense.gap());
    expect(grid > 0.8f * (800.0f - 60.0f - 40.0f), "the rows fill the band between the bars");
    expect(dense.cellHeight() >= standard.cellHeight() * opensu::ui::denseCells.scale * 0.9f,
           "each tile stays near the dense share of the standard tile");
    HomeLayoutInput few = input;
    few.items = 3;
    expect(HomeLayout{few}.rows() == 1, "a few tiles take one row");
    HomeLayoutInput covers = window(60, ScrollMode::Flow);
    covers.dense = opensu::ui::coverCells;
    const HomeLayout tall{covers};
    near(tall.cellWidth() / tall.cellHeight(), 2.0f / 3.0f, "a cover tile is 2:3");
    expect(tall.cellWidth() < standard.cellWidth(), "narrower, so more stand across the screen");
}

int main() try {
    denseFillsTheBand();
    visibleWindowIsSmallWhateverTheLibrary();
    scrollTrackSitsUnderTheRows();
    defaultViewport();
    categoryLevel();
    iconSizeScalesTheCells();
    iconSizeKeepsHitTestsAndWindowsConsistent();
    gapRule();
    denseScreen();
    flowMetrics();
    columnMajor();
    flowScrollKeepsFocusVisible();
    paged();
    pagedShrink();
    largerScreen();
    columnGrowth();
    pill();
    arrows();
    referenceCapture();
    slotsUnderThePointer();
    pagesUnderThePointer();
    slotOnPage();
    aSetPage();
    aSetPageOnATallScreen();
    aSetPagesWindowAndWells();
    slotOnASetPage();
    safeInsets();
    tallScreen();
    std::printf("home_layout: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
