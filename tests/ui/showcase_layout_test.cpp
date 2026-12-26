// Showcase's places, against the drawing at 1280 x 800, and on other windows.
#include "showcase_layout.hpp"

#include <array>
#include <cstdio>
#include <initializer_list>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::test::expect;
using opensu::test::near;
using opensu::ui::Rect;
using opensu::ui::ShowcaseLayout;
using opensu::ui::SlotRange;

ShowcaseLayout laidOut(float width, float height, float dp,
                       std::initializer_list<ShowcaseLayout::Row> rows) {
    return ShowcaseLayout{
        ShowcaseLayout::Input{.width = width, .height = height, .dp = dp, .rows = rows}};
}

void theDrawingsPlaces() {
    const ShowcaseLayout layout = laidOut(1280.0f, 800.0f, 1.5f, {{.count = 12}, {.count = 3}});
    near(layout.unit(), 1.0, "a unit is a pixel of the drawing");
    near(layout.rowsTop(), 392.0, "the rows start under the words");
    near(layout.art().height, 600.0, "the art is the drawing's 1280 x 600");
    const ShowcaseLayout::Place first = layout.place(0, 0.0f);
    near(first.titleY, 392.0, "the first row's title");
    near(first.coverWidth, 132.0, "its covers are the larger ones");
    near(first.top - first.coverHeight * (layout.focusGrow() - 1.0f) * 0.5f, 422.0,
         "the focused cover's top");
    const ShowcaseLayout::Place next = layout.place(1, 0.0f);
    near(next.titleY, 684.0, "the next row's title shows");
    near(next.coverWidth, 112.0, "over smaller covers");
    expect(layout.linesInView(0.0f).last == 2, "both rows are in view");
    const ShowcaseLayout::Place moved = layout.place(1, 1.0f);
    near(moved.titleY, 392.0, "Down brings the next row to the first one's height");
    near(moved.coverWidth, 132.0, "at its size");
    expect(layout.place(0, 1.0f).alpha == 0.0f && layout.linesInView(1.0f).first == 1,
           "the one passed is gone");
}

void theFocusedLineStandsClearOfThePrompts() {
    for (const float height : {480.0f, 632.0f, 800.0f, 1080.0f}) {
        for (const bool art : {true, false}) {
            ShowcaseLayout::Input input{.width = 1280.0f, .height = height, .dp = 1.5f, .rows = {}};
            input.prompts = 64.0f;
            input.art = art;
            input.names = true;
            input.rows = {{.count = 12}, {.count = 3}};
            const ShowcaseLayout layout{input};
            const ShowcaseLayout::Place first = layout.place(0, 0.0f);
            const float grown = first.coverHeight * (layout.focusGrow() - 1.0f) * 0.5f;
            expect(first.top + first.coverHeight + grown <= height - input.prompts,
                   "the focused cover ends above the prompts");
        }
    }
}

void withoutArtTheCoversAreLarge() {
    for (const float height : {800.0f, 632.0f}) {
        ShowcaseLayout::Input input{.width = 1280.0f, .height = height, .dp = 1.5f, .rows = {}};
        input.art = false;
        input.names = true;
        input.rows = {{.count = 12}, {.count = 3}};
        const ShowcaseLayout layout{input};
        near(layout.rowsTop(), 78.0, "the rows start under the sections");
        const ShowcaseLayout::Place first = layout.place(0, 0.0f);
        near(first.coverWidth, 240.0, "large");
        near(first.coverHeight, 360.0, "and upright");
        expect(first.top + first.coverHeight + 34.0f < height, "the names are in view");
    }
}

void squareCoversLeaveTheArtMoreRoom() {
    ShowcaseLayout::Input input{.width = 1280.0f, .height = 800.0f, .dp = 1.5f, .rows = {}};
    input.square = true;
    input.rows = {{.count = 12}, {.count = 3}};
    const ShowcaseLayout layout{input};
    const ShowcaseLayout::Place first = layout.place(0, 0.0f);
    near(first.coverHeight, first.coverWidth, "as tall as wide");
    near(layout.rowsTop(), 440.0, "the rows stand lower");
}

void rowsAtRestStandAsCloseAsTheFirst() {
    const ShowcaseLayout layout =
        laidOut(800.0f, 1280.0f, 1.5f, {{.count = 9}, {.count = 9}, {.count = 9}, {.count = 9}});
    const auto gap = [&layout](std::size_t line, float at) {
        const ShowcaseLayout::Place above = layout.place(line, at);
        return layout.place(line + 1, at).titleY - (above.titleY + ShowcaseLayout::titleRise) -
               above.coverHeight;
    };
    near(gap(1, 0.0f), gap(0, 0.0f), "the third row under the second as that under the first");
    near(gap(2, 0.0f), gap(0, 0.0f), "and the fourth");
    near(gap(2, 1.0f), gap(0, 0.0f), "wherever the focus is");
    near(layout.place(3, 3.0f).titleY, layout.rowsTop(), "the last comes to the first one's place");
}

void aRowScrollsNoFurtherThanItTakes() {
    const ShowcaseLayout layout = laidOut(1280.0f, 800.0f, 1.5f, {{.count = 12}});
    const auto& line = layout.lines().front();
    const float across = layout.coversAcross();
    expect(across > 8.0f && across < 9.0f, "eight covers and a little fit across");
    near(layout.keepInView(line, 7, 0.0f), 0.0, "the eighth cover is in view");
    near(layout.keepInView(line, 8, 0.0f), 9.0 - across, "the ninth scrolls just into view");
    near(layout.keepInView(line, 11, 0.0f), 12.0 - across, "the last stands at the far edge");
    near(layout.keepInView(line, 6, 12.0f - across), 12.0 - across, "going back moves nothing yet");
    near(layout.keepInView(line, 1, 12.0f - across), 1.0, "until the cover is off the near edge");
}

void aPageOfOneKindWraps() {
    const ShowcaseLayout layout =
        laidOut(1280.0f, 800.0f, 1.5f, {{.count = 3}, {.count = 20, .wraps = true}});
    expect(layout.lines().size() == 4, "twenty games are three lines of eight under the first row");
    expect(layout.lines()[1].titled && !layout.lines()[2].titled, "titled once");
    expect(layout.lines()[2].first == 11 && layout.lines()[3].count == 4, "in the shelf's order");
    expect(layout.lineOf(2) == 0 && layout.lineOf(3) == 1 && layout.lineOf(22) == 3,
           "each tile knows its line");
    near(layout.keepInView(layout.lines()[2], 7, 0.0f), 0.0, "a whole line never scrolls");
    const float titled = layout.place(1, 1.0f).top - layout.place(0, 1.0f).top;
    const float under = layout.place(2, 1.0f).top - layout.place(1, 1.0f).top;
    expect(under < titled, "and stands closer to the one it goes on from");
}

void everyWindowShowsTheWordsAndARow() {
    struct Window {
        float width;
        float height;
        float dp;
    };
    for (const Window& window : {Window{1920.0f, 1080.0f, 2.0f}, Window{3840.0f, 2160.0f, 4.0f},
                                 Window{1280.0f, 720.0f, 1.5f}, Window{2340.0f, 1080.0f, 2.8f},
                                 Window{1080.0f, 2340.0f, 2.8f}, Window{640.0f, 480.0f, 1.0f}}) {
        const ShowcaseLayout layout =
            laidOut(window.width, window.height, window.dp, {{.count = 9}, {.count = 9}});
        const Rect logo = layout.logo();
        expect(logo.y > layout.navY(), "the name stands under the sections");
        expect(logo.bottom() <= layout.metaY() && layout.metaY() < layout.rowsTop(),
               "the line about the game under it, then the rows");
        const ShowcaseLayout::Place row = layout.place(0, 0.0f);
        expect(row.top + row.coverHeight <= window.height, "a whole row fits");
        expect(layout.wholeCover().height > 0.0f, "a game without wide art has its cover's place");
        expect(layout.wholeCover().right() <= window.width, "inside the window");
    }
}

void theIconSizeSizesTheCovers() {
    const auto at = [](int level, float width, float height, float dp) {
        return ShowcaseLayout{ShowcaseLayout::Input{.width = width,
                                                    .height = height,
                                                    .dp = dp,
                                                    .iconLevel = level,
                                                    .rows = {{.count = 12}, {.count = 3}}}};
    };
    const float drawn = at(9, 1280.0f, 800.0f, 1.5f).coverWidth();
    near(drawn, 132.0, "the default level draws the drawing's covers");
    expect(at(1, 1280.0f, 800.0f, 1.5f).coverWidth() < drawn * 0.6f, "the least about half");
    expect(at(20, 1280.0f, 800.0f, 1.5f).coverWidth() > drawn * 1.6f, "the most far larger");
    expect(at(10, 1280.0f, 800.0f, 1.5f).coversAcross() <
               at(8, 1280.0f, 800.0f, 1.5f).coversAcross(),
           "fewer larger ones fit across");
    for (const int level : {1, 9, 14, 20}) {
        for (const auto& [width, height, dp] :
             {std::array{1920.0f, 1080.0f, 2.0f}, std::array{1280.0f, 720.0f, 1.5f},
              std::array{2340.0f, 1080.0f, 2.8f}, std::array{1080.0f, 2340.0f, 2.8f},
              std::array{640.0f, 480.0f, 1.0f}}) {
            const ShowcaseLayout layout = at(level, width, height, dp);
            const ShowcaseLayout::Place row = layout.place(0, 0.0f);
            expect(row.top + row.coverHeight <= height, "a whole row fits at any size");
            expect(layout.logo().y > layout.navY(), "under the name, which clears the sections");
            expect(layout.coversAcross() >= 2.0f, "with at least two across");
        }
    }
}

void aCutoutIsKeptClearOf() {
    const ShowcaseLayout layout{ShowcaseLayout::Input{
        .width = 1280.0f, .height = 800.0f, .dp = 1.5f, .left = 40.0f, .top = 30.0f, .rows = {}}};
    near(layout.left(), 96.0, "the words start past a cutout at the side");
    near(layout.navY(), 67.0, "the sections under one at the top");
    near(layout.art().x, 0.0, "the art fills the window still");
    expect(layout.linesInView(0.0f).size() == 0, "an empty shelf has no lines");
}

} // namespace

int main() try {
    theDrawingsPlaces();
    theFocusedLineStandsClearOfThePrompts();
    withoutArtTheCoversAreLarge();
    squareCoversLeaveTheArtMoreRoom();
    rowsAtRestStandAsCloseAsTheFirst();
    aRowScrollsNoFurtherThanItTakes();
    aPageOfOneKindWraps();
    everyWindowShowsTheWordsAndARow();
    theIconSizeSizesTheCovers();
    aCutoutIsKeptClearOf();
    std::printf("showcase layout: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
