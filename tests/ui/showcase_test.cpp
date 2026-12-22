// Showcase's focus: across a row and between rows, up to the buttons and the sections, what a
// press does on each, the pointer and a finger; and the words it says about a tile.
#include "showcase.hpp"

#include <chrono>
#include <cstddef>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "showcase_words.hpp"
#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu;
using namespace std::chrono_literals;
using gpu2d::ui::Direction;
using opensu::test::expect;
using Kind = ui::HomeStyle::Press::Kind;
using Tone = ui::ShowcaseFact::Tone;

library::Game game(int index) {
    library::Game made;
    made.id = "rom:" + std::to_string(index);
    made.title = "Game " + std::to_string(index);
    made.source = library::Source::Steam;
    made.installed = true;
    return made;
}

/// Three games, twelve, then a console alone.
library::RowedShelf rows() {
    library::RowedShelf shelf;
    for (int i = 0; i < 15; ++i) {
        shelf.items.emplace_back(game(i));
    }
    shelf.items.emplace_back(library::Console{.system = "gb", .label = "Game Boy", .games = 3});
    shelf.rows = {{.id = "recent", .title = "Continue playing", .count = 3},
                  {.id = "launcher:steam", .title = "Steam", .count = 12},
                  {.id = "consoles", .title = "Consoles", .count = 1}};
    return shelf;
}

struct Rig {
    test::FakeInterfaceText text;
    gpu2d::ImageLoader images;
    ui::IconAtlas icons{".", images};
    ui::ConsoleArt consoleArt{icons, images};
    ui::ShelfTiles tiles{images};
    ui::Showcase style{tiles, text, icons, consoleArt, images};
    ui::HomeStyle::Clock::time_point now{ui::HomeStyle::Clock::now()};

    explicit Rig(library::RowedShelf shelf = rows()) {
        style.setFrame({.width = 1280, .height = 800, .dp = 1.5f, .slop = 12.0f});
        style.setTabs({{.tab = {library::Section::Home}, .label = "Home"},
                       {.tab = {library::Section::Library}, .label = "Library"}});
        style.setSection({library::Section::Home});
        tiles.set(std::move(shelf));
        style.shelfSet(0);
        frame();
    }

    void frame() {
        now += 1s;
        style.tick(now);
    }
    bool move(Direction direction) {
        const bool moved = style.move(direction);
        frame();
        return moved;
    }
    /// The middle of the spot `index`, found as a pointer finds it.
    [[nodiscard]] gpu2d::Point spot(std::size_t index) const {
        for (int y = 1; y < 800; y += 6) {
            for (int x = 1; x < 1280; x += 6) {
                const gpu2d::Point at{static_cast<float>(x), static_cast<float>(y)};
                if (const auto under = style.at(at); under && under->index == index) {
                    return at;
                }
            }
        }
        test::fail("the spot is on the screen");
    }
};

void theDpadMovesThroughTheRows() {
    Rig rig;
    expect(rig.style.focusIndex() == 0 && rig.style.pressed().kind == Kind::Play,
           "the first game has the focus, and A plays it");
    expect(!rig.move(Direction::Left), "nothing is left of the first");
    rig.move(Direction::Right);
    rig.move(Direction::Right);
    expect(rig.style.focusIndex() == 2 && !rig.move(Direction::Right), "a row ends at its last");
    rig.move(Direction::Down);
    expect(rig.style.focusIndex() == 3, "a row not been in starts at its first");
    rig.move(Direction::Right);
    rig.move(Direction::Down);
    expect(rig.style.focusIndex() == 15 && rig.style.pressed().kind == Kind::Tile,
           "a console opens");
    expect(!rig.move(Direction::Down), "nothing is under the last row");
    rig.move(Direction::Up);
    expect(rig.style.focusIndex() == 4, "a row is come back to where it was left");
    rig.move(Direction::Up);
    expect(rig.style.focusIndex() == 2, "each one");
}

void theButtonsAndTheSectionsStandAbove() {
    Rig rig;
    rig.move(Direction::Right);
    rig.move(Direction::Up);
    expect(rig.style.focusIndex() == 1 && rig.style.pressed().kind == Kind::Play,
           "Up from the first row is on Play, the game still shown");
    rig.move(Direction::Right);
    expect(rig.style.pressed().kind == Kind::Details, "then its details");
    rig.move(Direction::Right);
    expect(rig.style.pressed().kind == Kind::Menu && !rig.move(Direction::Right),
           "then its menu, the last");
    rig.move(Direction::Up);
    const ui::HomeStyle::Press home = rig.style.pressed();
    expect(home.kind == Kind::Tab && home.tab.section == library::Section::Home,
           "above are the sections, on the one shown");
    rig.move(Direction::Right);
    expect(rig.style.pressed().tab.section == library::Section::Library, "Library beside it");
    rig.move(Direction::Right);
    expect(rig.style.pressed().kind == Kind::Settings, "and Settings");
    expect(!rig.move(Direction::Up), "nothing is above them");
    rig.move(Direction::Down);
    rig.move(Direction::Down);
    expect(rig.style.focusIndex() == 1 && rig.style.pressed().kind == Kind::Play,
           "Down goes back to the game");
}

void theFocusStaysThroughANewShelf() {
    Rig rig;
    rig.move(Direction::Up);
    rig.move(Direction::Up);
    rig.move(Direction::Right);
    rig.style.setSection({library::Section::Library});
    rig.tiles.set(rows());
    rig.style.shelfSet(0);
    expect(rig.style.pressed().kind == Kind::Tab, "a section chosen keeps the focus on it");
    rig.style.setSection({library::Section::Home});
    expect(rig.style.pressed().tab.section == library::Section::Home,
           "the bumpers take the focus along with the section");
    rig.style.setSection({library::Section::Library});
    rig.move(Direction::Down);
    rig.move(Direction::Right);
    rig.style.shelfUpdated(rig.style.focusIndex(), false);
    expect(rig.style.pressed().kind == Kind::Details, "a refresh leaves the focus on the buttons");
    expect(rig.style.focusTile(4) && rig.style.pressed().kind == Kind::Play,
           "a tile focused by the app takes it");
}

void anEmptyShelfLeavesTheSections() {
    Rig rig{library::RowedShelf{}};
    expect(rig.style.pressed().kind == Kind::Tab && rig.style.focusedTile() == nullptr,
           "with no tiles the sections have the focus");
    expect(!rig.move(Direction::Down), "and nothing under them");
    rig.tiles.set(rows());
    rig.style.shelfUpdated(0, true);
    expect(rig.style.pressed().kind == Kind::Play, "the first tiles take it");
}

void aFingerShowsAGameThenPlaysIt() {
    Rig rig;
    rig.style.focus(1);
    expect(rig.style.pressed().kind == Kind::Play, "a click plays what the pointer is on");
    rig.frame();
    rig.style.setTouch({.touching = true});
    rig.style.focus(2);
    expect(rig.style.pressed().kind == Kind::Nothing, "a finger's first press on a game shows it");
    rig.frame();
    expect(!rig.style.focus(2) && rig.style.pressed().kind == Kind::Play, "the next one plays it");
}

void thePointerReachesEverySpot() {
    Rig rig;
    const std::size_t sections = rig.tiles.tiles().size();
    for (const std::size_t index : {std::size_t{0}, std::size_t{2}, std::size_t{3}, sections,
                                    sections + 2, sections + 3, sections + 5}) {
        const gpu2d::Point at = rig.spot(index);
        expect(at.x > 0.0f, "each spot is found under the pointer");
    }
    rig.style.focus(sections + 2);
    expect(rig.style.pressed().kind == Kind::Settings, "Settings is the third section");
    rig.style.focus(sections + 4);
    expect(rig.style.pressed().kind == Kind::Details, "Details the second button");
    expect(rig.style.isTile(0) && !rig.style.isTile(sections), "only a tile has a menu of its own");
}

void aDragScrollsTheRowUnderIt() {
    Rig rig;
    rig.move(Direction::Down);
    const gpu2d::Point from = rig.spot(5);
    const auto before = rig.style.at(from);
    rig.style.holdAt(from);
    rig.style.drag({-146.0f, 0.0f});
    const auto after = rig.style.at(from);
    expect(before && after && after->index == before->index + 1, "across, the row follows");
    rig.style.release({0.0f, 0.0f});
    rig.style.holdAt(from);
    rig.style.drag({0.0f, 120.0f});
    expect(rig.style.focusIndex() < 3, "down, the rows step");
    rig.style.release({0.0f, 0.0f});
}

void theWordsSayWhatIsKnown() {
    const auto now = std::chrono::system_clock::now();
    ui::Tile tile;
    library::Game played = game(1);
    played.lastPlayed = now - 72h;
    played.playtimeMinutes = 12 * 60 + 5;
    played.favourite = true;
    tile.item = played;
    std::vector<ui::ShowcaseFact> facts = ui::showcaseFacts(tile, now);
    expect(facts.size() == 4 && facts[0].text == "Played 3 days ago" &&
               facts[1].text == "12 hours" && facts[2].text == "Steam" &&
               facts[3].tone == Tone::Favourite,
           "when, how long, where from, and that it is a favourite");
    library::Game absent = game(2);
    absent.installed = false;
    tile.item = absent;
    facts = ui::showcaseFacts(tile, now);
    expect(facts.front().text == "Never played" && facts.back().text == "Not installed" &&
               facts.back().tone == Tone::Notice,
           "and what stands in its way");
    expect(ui::showcaseButtons(&tile).front().label == "Install" &&
               ui::showcaseButtons(&tile).front().press.kind == Kind::Play,
           "one not installed offers to install");
    expect(ui::showcaseButtons(nullptr).empty(), "nothing in focus has no buttons");
    const auto fingers = ui::showcaseSections({}, {.touching = true, .back = true});
    expect(fingers.front().press.kind == Kind::Back && fingers.back().press.kind == Kind::Guide,
           "a finger gets Back and the Guide menu");
}

} // namespace

int main() try {
    theDpadMovesThroughTheRows();
    theButtonsAndTheSectionsStandAbove();
    theFocusStaysThroughANewShelf();
    anEmptyShelfLeavesTheSections();
    aFingerShowsAGameThenPlaysIt();
    thePointerReachesEverySpot();
    aDragScrollsTheRowUnderIt();
    theWordsSayWhatIsKnown();
    std::printf("showcase: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
