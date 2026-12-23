// The mapping page's board: focus moving spatially over the chips and the strip, the d-pad and the
// face buttons moved in as diamonds, the bindings panel's rows under their levels' headings, the
// strip scrolling to a chord, the picker's tiles in lines and moved over in 2D, its tabs stepped
// with their tiles alone shown, the scroll bar and the half line when more are below, and the
// popover kept inside the card beside the chip.
#include "mapping_page.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <deque>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "gpu2d/ui/scroll_bar.hpp"
#include "input/shortcuts.hpp"
#include "paint.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu::ui;
using opensu::gamepad::Button;
using opensu::test::expect;
using opensu::test::need;

constexpr std::array padButtons{Button::A,  Button::B,    Button::X,      Button::Y,
                                Button::L1, Button::R1,   Button::L2,     Button::R2,
                                Button::L3, Button::R3,   Button::Select, Button::Start,
                                Button::Up, Button::Down, Button::Left,   Button::Right,
                                Button::L4, Button::R4,   Button::L5,     Button::R5};

MappingItem stripItem(std::string id, bool trailing, std::vector<std::string> glyphs = {}) {
    MappingItem item;
    item.id = std::move(id);
    item.trailing = trailing;
    item.glyphs = std::move(glyphs);
    item.label = item.id;
    return item;
}

/// A game's items as the editor fills them: Steam Input, the pad and back buttons, `chords` chords,
/// Add chord and Reset.
std::vector<MappingItem> gameItems(std::size_t chords) {
    std::vector<MappingItem> items{stripItem("steam", true)};
    for (const Button button : padButtons) {
        MappingItem item;
        item.id = "button." + std::string{opensu::gamepad::name(button)};
        item.button = button;
        item.glyphs = {std::string{opensu::input::glyphOf(button)}};
        items.push_back(std::move(item));
    }
    for (std::size_t i = 0; i < chords; ++i) {
        MappingItem chord = stripItem("chord.l2." + std::to_string(i), false, {"LT", "A"});
        chord.chord = {Button::L2, Button::A};
        items.push_back(std::move(chord));
    }
    items.push_back(stripItem("add", false));
    items.push_back(stripItem("reset", true));
    return items;
}

MappingPage openPage(std::size_t chords) {
    MappingPage page;
    page.open("Controls · Kirby", gameItems(chords), "This game's own mapping");
    return page;
}

/// Moves `page` once `direction`'s way and names where focus is.
std::string step(MappingPage& page, Direction direction) {
    page.move(direction);
    return std::string{page.focusName()};
}

/// Moves `page`'s focus (its choice while picking) to `target` with direction presses, found on
/// copies of the page; reports whether a path got there.
bool walkTo(MappingPage& page, std::size_t target) {
    const bool picking = page.mode() == MappingMode::Picking;
    const auto at = [picking](const MappingPage& shown) {
        return picking ? shown.choice() : shown.focus();
    };
    std::deque<MappingPage> queue{page};
    std::set<std::size_t> seen{at(page)};
    while (!queue.empty()) {
        MappingPage next = std::move(queue.front());
        queue.pop_front();
        if (at(next) == target) {
            page = std::move(next);
            return true;
        }
        for (const Direction direction :
             {Direction::Up, Direction::Down, Direction::Left, Direction::Right}) {
            MappingPage moved = next;
            if (moved.move(direction) && seen.insert(at(moved)).second) {
                queue.push_back(std::move(moved));
            }
        }
    }
    return false;
}

bool inside(const Rect& inner, const Rect& outer) {
    constexpr float slack = 0.01f;
    return inner.x >= outer.x - slack && inner.y >= outer.y - slack &&
           inner.right() <= outer.right() + slack && inner.bottom() <= outer.bottom() + slack;
}

bool overlaps(const Rect& one, const Rect& two) {
    return one.x < two.right() && two.x < one.right() && one.y < two.bottom() &&
           two.y < one.bottom();
}

/// The index of the item `id` in `page`.
std::size_t indexOf(const MappingPage& page, std::string_view id) {
    const auto found = std::ranges::find(page.items(), id, &MappingItem::id);
    expect(found != page.items().end(), "the item is on the page");
    return static_cast<std::size_t>(found - page.items().begin());
}

/// `page` focused on the item `id`, walked there with direction presses.
MappingPage focusedOn(MappingPage page, std::string_view id) {
    expect(walkTo(page, indexOf(page, id)), "focus reaches the item");
    return page;
}

void focusMovesOverTheBoard() {
    MappingPage page = openPage(0);
    expect(page.state() == "board" && page.focusName() == "button.a", "opens on A");
    expect(step(page, Direction::Up) == "button.y", "Y straight above A, past the diagonals");
    expect(step(page, Direction::Left) == "button.x",
           "Left from the diamond's top, its left point");
    page = focusedOn(openPage(0), "button.b");
    expect(step(page, Direction::Left) == "button.x", "X across the diamond from B");
    expect(step(page, Direction::Left) == "button.right", "the d-pad across the middle");
    page = openPage(0);
    expect(step(page, Direction::Down) == "steam", "the strip under A, the stick too far aside");
    expect(step(page, Direction::Left) == "add", "Left along the strip, past the board above");
    expect(step(page, Direction::Right) == "steam", "and back");

    page = focusedOn(openPage(0), "button.l2");
    expect(!page.move(Direction::Up), "the shoulders are the top edge");
    expect(step(page, Direction::Right) == "button.l1", "L1 beside L2");
    page = focusedOn(openPage(0), "button.select");
    expect(step(page, Direction::Down) == "button.l3", "the left stick below Select");
    expect(step(page, Direction::Right) == "button.r3", "the right stick beside it");
    page = focusedOn(openPage(0), "button.left");
    expect(step(page, Direction::Up) == "button.up" &&
               step(page, Direction::Left) == "button.left" &&
               step(page, Direction::Down) == "button.down" &&
               step(page, Direction::Right) == "button.right" &&
               step(page, Direction::Left) == "button.left",
           "the d-pad moves as a diamond: each direction to its point");
    page = focusedOn(openPage(0), "button.x");
    expect(step(page, Direction::Up) == "button.y" && step(page, Direction::Right) == "button.b" &&
               step(page, Direction::Down) == "button.a",
           "and so do the face buttons");
    page = focusedOn(openPage(0), "button.left");
    expect(step(page, Direction::Left) == "add", "past the d-pad's left the strip's first chip");
    expect(!page.move(Direction::Left), "which is the left edge");
}

void theStripScrollsToTheFocusedChord() {
    MappingPage page = openPage(8);
    const Rect frame{0.0f, 0.0f, 1280.0f, 800.0f};
    const MappingLayout before = page.layout(frame, 1.5f);
    const std::size_t add = indexOf(page, "add");
    expect(!inside(before.slots[add].chip, before.chordWindow),
           "with eight chords Add chord starts out of view");
    page = focusedOn(page, "add");
    const MappingLayout after = page.layout(frame, 1.5f);
    expect(inside(after.slots[add].chip, after.chordWindow), "the strip scrolls it into view");
    const Rect& reset = after.slots.back().chip;
    expect(!overlaps(reset, after.chordWindow) && inside(reset, after.card),
           "Reset stays at the right end, apart");
    expect(step(page, Direction::Left) == "chord.l2.7", "Left along the strip to the last chord");
}

void theBoardFitsTheCard() {
    const MappingPage page = openPage(1);
    for (const Rect frame : {Rect{0, 0, 1280, 800}, Rect{0, 0, 1920, 1080}, Rect{0, 0, 800, 480}}) {
        const MappingLayout layout = page.layout(frame, 1.5f);
        expect(inside(layout.card, frame), "the card fits the frame");
        expect(inside(layout.board, layout.card) && inside(layout.hints, layout.card),
               "the board and hints are on it");
        for (std::size_t i = 0; i < layout.slots.size(); ++i) {
            const MappingSlot& slot = layout.slots[i];
            if (slot.side == CalloutSide::Inside) {
                continue;
            }
            expect(inside(slot.chip, layout.board) && inside(slot.callout, layout.board),
                   "each chip and callout is on the board");
            for (std::size_t j = 0; j < layout.slots.size(); ++j) {
                if (j != i && layout.slots[j].side != CalloutSide::Inside) {
                    expect(!overlaps(slot.callout, layout.slots[j].chip) &&
                               (j < i || !overlaps(slot.callout, layout.slots[j].callout)),
                           "no callout runs into another chip or callout");
                }
            }
        }
    }
}

MappingPick buttonPick();

/// A panel row: a level's heading when `heading`, else a binding (`glyphs` set) or Chord.
MappingItem panelRow(std::string id, bool heading, std::vector<std::string> glyphs = {}) {
    MappingItem row;
    row.id = std::move(id);
    row.heading = heading;
    row.label = row.id;
    row.glyphs = std::move(glyphs);
    return row;
}

/// A's bindings at two levels: the game's with a chord, then every game's.
std::vector<MappingItem> aRows() {
    return {panelRow("This game", true),
            panelRow("game:button.a", false, {"A"}),
            panelRow("game:chord.l2.a", false, {"LT", "A"}),
            panelRow("game:withChord", false),
            panelRow("All games", true),
            panelRow("global:button.a", false, {"A"}),
            panelRow("global:withChord", false)};
}

void theBindingsPanelSitsRightOfTheBoard() {
    MappingPage page;
    page.open("Controls · Kirby", gameItems(0), "This game's own mapping", true);
    page.showPanel(aRows());
    expect(!openPage(0).layout(Rect{0, 0, 1920, 1080}, 1.5f).panel,
           "a page opened without the panel has none");
    for (const Rect frame : {Rect{0, 0, 1280, 800}, Rect{0, 0, 1920, 1080}, Rect{0, 0, 800, 480}}) {
        const MappingLayout layout = page.layout(frame, 1.5f);
        expect(layout.panel.has_value(), "the page has the panel");
        if (!layout.panel) {
            continue;
        }
        const MappingPanel& panel = *layout.panel;
        expect(inside(layout.card, frame) && inside(panel.box, layout.card),
               "the wider card fits the frame and holds the panel");
        expect(!overlaps(panel.box, layout.chordWindow) && !overlaps(panel.box, layout.note),
               "the panel is clear of the strip and the note");
        for (const MappingSlot& slot : layout.slots) {
            expect(!overlaps(panel.box, slot.chip) && !overlaps(panel.box, slot.callout),
                   "and of every chip and callout");
        }
        expect(panel.rows.size() == 7 && panel.rows[0].height < panel.rows[1].height,
               "a row each, a heading lower than a binding");
        for (std::size_t i = 0; i < 4; ++i) {
            expect(inside(panel.rows[i], panel.body), "the first level's rows are in view");
        }
    }
    expect(page.state() == "board" && page.openPanel() && page.state() == "panel" &&
               page.focusName() == "game:button.a",
           "the panel takes focus on the first binding, past the heading");
    expect(!page.move(Direction::Up), "the heading is not a row to focus");
    expect(step(page, Direction::Down) == "game:chord.l2.a" &&
               step(page, Direction::Down) == "game:withChord" &&
               step(page, Direction::Down) == "global:button.a" &&
               step(page, Direction::Down) == "global:withChord" && !page.move(Direction::Down) &&
               !page.move(Direction::Right),
           "Down walks the rows past the next heading, and no further");
    expect(step(page, Direction::Up) == "global:button.a", "Up walks back");
    page.pick(buttonPick());
    page.showPanel(aRows());
    page.back("note");
    expect(page.state() == "panel" && page.focusName() == "global:button.a",
           "the picker goes back to the row it opened from, kept through a refresh");
    std::vector<MappingItem> fewer = aRows();
    fewer.erase(fewer.begin() + 2);
    page.showPanel(fewer);
    expect(page.focusName() == "global:button.a", "a row kept by its id when another goes");
    page.closePanel();
    expect(page.state() == "board" && page.focusName() == "button.a",
           "closing the panel leaves focus on the button");
    page.showPanel({});
    expect(!page.openPanel(), "with no rows there is no panel to enter");
}

MappingPick buttonPick() {
    MappingPick pick{{"A"}, {}, {}, 0};
    const std::array<std::pair<const char*, std::size_t>, 16> keys{{{"A", 0},
                                                                    {"B", 0},
                                                                    {"X", 0},
                                                                    {"Y", 0},
                                                                    {"LT", 1},
                                                                    {"LB", 1},
                                                                    {"RB", 1},
                                                                    {"RT", 1},
                                                                    {"UP", 2},
                                                                    {"DOWN", 2},
                                                                    {"LEFT", 2},
                                                                    {"RIGHT", 2},
                                                                    {"L3", 3},
                                                                    {"R3", 3},
                                                                    {"-", 4},
                                                                    {"+", 4}}};
    for (const auto& [key, group] : keys) {
        pick.choices.push_back(MappingChoice{{key}, key, group});
    }
    pick.choices.push_back(MappingChoice{{}, "Nothing", 5});
    pick.choices.push_back(MappingChoice{{"-", "+"}, "Select + Start", 5});
    return pick;
}

void thePickerIsAGrid() {
    const std::vector<Rect> tiles = pickerFocusBoxes(buttonPick(), 0);
    expect(tiles[0].y == tiles[7].y && tiles[8].y == tiles[15].y && tiles[16].y == tiles[17].y &&
               tiles[0].y < tiles[8].y && tiles[8].y < tiles[16].y,
           "face and shoulders, then d-pad, sticks and Select/Start, then Nothing and both");
    expect(tiles[4].x - tiles[3].right() > tiles[1].x - tiles[0].right(),
           "a group stands apart from the next");
    expect(tiles[17].width > tiles[0].width && tiles[16].width > tiles[17].width,
           "two glyphs take a wider tile, a word wider still");

    MappingPage page = openPage(0);
    MappingPick pick = buttonPick();
    pick.current = 1;
    page.pick(pick);
    expect(page.state() == "picking" && page.choice() == 1 && page.focusName() == "B",
           "the picker opens on the output in force");
    expect(step(page, Direction::Right) == "X" && step(page, Direction::Down) == "LEFT",
           "Right along the line, Down to the tile below");
    expect(step(page, Direction::Down) == "Select + Start" && !page.move(Direction::Down),
           "Down to the nearest tile of the last line, an edge");
    expect(step(page, Direction::Left) == "Nothing", "Nothing beside it");
    expect(step(page, Direction::Up) == "DOWN", "Up to the tile nearest above");
    page.back("note");
    expect(page.state() == "board" && page.focusName() == "button.a", "B goes back to the board");
}

void thePopoverStaysInsideTheCardBesideTheChip() {
    MappingPick chord{{"LT", "A"}, {}, {}, 0};
    for (std::size_t i = 0; i < 11; ++i) {
        chord.choices.push_back(MappingChoice{{}, "Action " + std::to_string(i), 0});
    }
    for (const MappingChoice& button : buttonPick().choices) {
        if (!button.glyphs.empty() && button.glyphs.size() == 1) {
            chord.choices.push_back(MappingChoice{button.glyphs, button.label, 1 + button.group});
            chord.choices.push_back(MappingChoice{{"-", button.glyphs.front()}, button.label, 7});
        }
    }
    chord.choices.push_back(MappingChoice{{}, "Remove", 8});
    const MappingPick steam{
        {}, "Steam Input", {{{}, "As every game (Off)", 0, true}, {{}, "On"}, {{}, "Off"}}, 0};
    const Rect frame{0.0f, 0.0f, 1280.0f, 800.0f};
    for (const MappingPick& pick : {buttonPick(), chord, steam}) {
        for (std::size_t item = 0; item < gameItems(2).size(); ++item) {
            MappingPage page = openPage(2);
            expect(walkTo(page, item), "focus reaches every item");
            page.pick(pick);
            for (std::size_t choice = 0; choice < pick.choices.size(); ++choice) {
                expect(walkTo(page, choice), "focus reaches every tile");
                const MappingLayout layout = page.layout(frame, 1.5f);
                const MappingPopover& popover = need(layout.popover, "the picker is up");
                expect(inside(popover.box, layout.card) && !overlaps(popover.box, layout.hints) &&
                           !overlaps(popover.box, layout.title) &&
                           !overlaps(popover.box, layout.note),
                       "the popover is inside the card, clear of the title, note and hints");
                expect(inside(popover.body, popover.box), "its tiles' window is inside it");
                expect(inside(popover.tiles[choice], popover.body),
                       "the focused tile is scrolled into view");
            }
        }
    }

    // Beside the chip when there is room: A on the right flips the popover to its left.
    MappingPage page = openPage(0);
    page.pick(buttonPick());
    const MappingLayout layout = page.layout(frame, 1.5f);
    const MappingSlot& a = layout.slots[page.focus()];
    const Rect& box = need(layout.popover, "the picker is up").box;
    expect(!overlaps(box, a.chip) && !overlaps(box, a.callout),
           "the popover leaves the chip and its callout in view");
    expect(box.right() <= a.chip.x, "flipped to the chip's left");
}

/// A button's picker in three tabs: its buttons, sixty keys that run past the window, and one
/// combination; Remove on every tab.
MappingPick tabbedPick() {
    MappingPick pick = buttonPick();
    pick.tabs = {"Controller buttons", "Keyboard keys", "Frequent shortcuts"};
    for (std::size_t key = 0; key < 160; ++key) {
        pick.choices.push_back(MappingChoice{{}, "K" + std::to_string(key), key / 26, false, 1});
    }
    pick.choices.push_back(MappingChoice{{}, "Alt+F4", 0, false, 2});
    pick.choices.push_back(MappingChoice{{}, "Remove", 9, false, everyTab});
    return pick;
}

/// The index of the choice labelled `label` in `pick`.
std::size_t choiceOf(const MappingPick& pick, std::string_view label) {
    const auto found = std::ranges::find(pick.choices, label, &MappingChoice::label);
    expect(found != pick.choices.end(), "the picker has the choice");
    return static_cast<std::size_t>(found - pick.choices.begin());
}

void thePickerHasTabsAndShowsMoreBelow() {
    const Rect frame{0.0f, 0.0f, 1280.0f, 800.0f};
    MappingPage page = focusedOn(openPage(0), "button.r5");
    MappingPick pick = tabbedPick();
    pick.current = 1;
    page.pick(pick);
    expect(page.tab() == 0 && page.tabName() == "Controller buttons" && page.focusName() == "B",
           "the picker opens on the tab of the choice in force");
    const MappingLayout first = page.layout(frame, 1.5f);
    const MappingPopover& opened = need(first.popover, "the picker is up");
    expect(opened.tabs.size() == 3 && inside(opened.tabs.back(), opened.box) &&
               opened.tabs[0].bottom() <= opened.tabs[1].y &&
               opened.tabs[0].right() <= opened.body.x,
           "its tabs stand down its left side, beside the tiles");
    expect(opened.tiles[choiceOf(pick, "K0")].width == 0.0f &&
               opened.tiles[choiceOf(pick, "Remove")].width > 0.0f,
           "only the tab's tiles are laid out, and Remove is on it");
    expect(opened.scroll.limit == 0.0f, "the buttons fit, so no scroll bar");
    expect(!walkTo(page, choiceOf(pick, "K0")), "focus does not reach another tab's tiles");

    expect(page.stepTab(1) && page.tabName() == "Keyboard keys" && page.focusName() == "K0",
           "RB shows the next tab, on its first tile");
    const MappingLayout keys = page.layout(frame, 1.5f);
    const MappingPopover& listed = need(keys.popover, "the picker is up");
    expect(listed.box.width == opened.box.width && listed.box.height == opened.box.height,
           "the popover keeps its size from tab to tab");
    expect(listed.scroll.limit > 0.0f, "the keys run past the window");
    const gpu2d::Rect thumb = gpu2d::ui::scrollThumb(onCanvas(listed.track), listed.scroll, 1.0f);
    expect(thumb.height > 0.0f && thumb.height < listed.track.height && thumb.y == listed.track.y &&
               listed.track.x >= listed.body.right() && inside(listed.track, listed.box),
           "a scroll bar beside them, its thumb at the top");
    expect(std::ranges::any_of(listed.tiles,
                               [&listed](const Rect& tile) {
                                   return tile.y < listed.body.bottom() &&
                                          tile.bottom() > listed.body.bottom();
                               }),
           "the last line shown is cut, so the next ones read as more below");
    expect(walkTo(page, choiceOf(pick, "K159")), "Down reaches the last key");
    const MappingLayout bottom = page.layout(frame, 1.5f);
    const MappingPopover& scrolled = need(bottom.popover, "the picker is up");
    expect(inside(scrolled.tiles[choiceOf(pick, "K159")], scrolled.body) &&
               scrolled.scroll.offset > 0.0f,
           "the window scrolls to it and the thumb moves down");
    expect(walkTo(page, choiceOf(pick, "Remove")), "Remove is reachable on this tab too");

    expect(page.stepTab(1) && page.tabName() == "Frequent shortcuts" && !page.stepTab(1),
           "RB stops at the last tab");
    expect(page.showTab("Controller buttons") && page.focusName() == "A" &&
               !page.showTab("Nowhere"),
           "a tab is shown by name");
    page.back("note");
    expect(page.tabName().empty(), "back on the board no tab is named");
}

void aHandheldHasItsOwnBoard() {
    std::vector<MappingItem> items = gameItems(0);
    std::erase_if(items, [](const MappingItem& item) {
        return item.button == Button::L5 || item.button == Button::R5;
    });
    MappingPage page;
    page.drawOn(MappingPad::Handheld);
    page.open("Controls · Kirby", std::move(items), "This game's own mapping");
    const MappingLayout layout = page.layout(Rect{0, 0, 1920, 1080}, 1.5f);
    for (std::size_t i = 0; i < layout.slots.size(); ++i) {
        const MappingSlot& slot = layout.slots[i];
        expect(inside(slot.chip, layout.card) && inside(slot.callout, layout.card),
               "every chip and callout is on the card");
        for (std::size_t j = i + 1; j < layout.slots.size(); ++j) {
            expect(!overlaps(slot.chip, layout.slots[j].chip), "no two chips overlap");
        }
    }
    expect(page.focusItem("button.l3") && step(page, Direction::Down) == "button.up",
           "the d-pad is under the left stick");
    expect(page.focusItem("button.a") && step(page, Direction::Down) == "button.r3",
           "the right stick is under the face buttons");
}

} // namespace

int main() try {
    focusMovesOverTheBoard();
    theStripScrollsToTheFocusedChord();
    theBoardFitsTheCard();
    aHandheldHasItsOwnBoard();
    thePickerIsAGrid();
    theBindingsPanelSitsRightOfTheBoard();
    thePopoverStaysInsideTheCardBesideTheChip();
    thePickerHasTabsAndShowsMoreBelow();
    std::printf("mapping_page: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
