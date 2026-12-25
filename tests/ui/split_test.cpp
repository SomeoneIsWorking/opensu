// Split's focus: down the names and by letter, into the header and the page's controls;
// what a press does on each; the pointer and a finger; and what the page asks for and says.
#include "split.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "split_words.hpp"
#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu;
using namespace std::chrono_literals;
using gpu2d::ui::Direction;
using opensu::test::expect;
using Kind = ui::HomeStyle::Press::Kind;
using library::Section;

library::Game named(const std::string& title) {
    library::Game game;
    game.id = "steam:" + title;
    game.title = title;
    game.source = library::Source::Steam;
    game.installed = true;
    return game;
}

/// Three letters and a digit: 0 is "#", 1-10 A, 11-20 B, 21-40 C.
library::RowedShelf games() {
    library::RowedShelf shelf;
    shelf.items.emplace_back(named("1942"));
    for (int i = 0; i < 40; ++i) {
        const std::string letter = i < 10 ? "A" : i < 20 ? "B" : "C";
        shelf.items.emplace_back(named(letter + " game " + std::to_string(i)));
    }
    return shelf;
}

ui::HomeStyle::Places places() {
    return {.folders = {library::FolderTile{.id = "party", .name = "Party", .icon = "people"},
                        library::Launcher{.source = library::Source::Steam, .games = 1062}},
            .open = {},
            .sort = "Name",
            .byName = true};
}

struct Rig {
    test::FakeInterfaceText text;
    gpu2d::ImageLoader images;
    ui::IconAtlas icons{".", images};
    ui::ConsoleArt consoleArt{icons, images};
    ui::ShelfTiles tiles{images};
    observe::Observable<ui::GamePageFacts> facts;
    ui::Split style{tiles, text, icons, consoleArt, images};
    ui::HomeStyle::Clock::time_point now{ui::HomeStyle::Clock::now()};

    explicit Rig(int width = 1280, int height = 800) {
        style.follow(facts);
        style.setFrame({.width = width,
                        .height = height,
                        .dp = 1.5f,
                        .flingSeconds = 0.3f,
                        .rowText = 23.25f});
        style.setTabs({{.tab = {Section::Home}, .label = "Home"},
                       {.tab = {Section::Library}, .label = "Library"}});
        style.setPlaces(places());
        style.setSection({Section::Library});
        style.setTrail({{.label = "Library", .tab = {Section::Library}}});
        style.setStatus({.clock = "18:40", .battery = {}});
        show(games());
    }

    void show(library::RowedShelf shelf) {
        tiles.set(std::move(shelf));
        style.shelfSet(0);
        frame();
    }
    void frame() {
        now += 1s;
        style.tick(now);
        style.settle();
    }
    bool move(Direction direction) {
        const bool moved = style.move(direction);
        frame();
        return moved;
    }
    /// Tells the page of the focused game that it has settings and `versions` other versions.
    void tell(int versions) {
        ui::GamePageFacts next{.gameId = style.asks().get().gameId, .settings = true};
        for (int i = 0; i < versions; ++i) {
            next.versions.push_back({.gameId = "version:" + std::to_string(i),
                                     .name = "Version " + std::to_string(i),
                                     .note = "Not installed"});
        }
        facts.set(std::move(next));
        frame();
    }
    [[nodiscard]] Kind press() const {
        return style.pressed().kind;
    }
};

void theDpadGoesDownTheNames() {
    Rig rig;
    expect(rig.style.focusIndex() == 0 && rig.press() == Kind::Play, "A on a name plays it");
    for (int i = 0; i < 40; ++i) {
        rig.move(Direction::Down);
    }
    expect(rig.style.focusIndex() == 40 && !rig.move(Direction::Down), "to the last");
    expect(rig.style.tilesSeen().back().contains(40), "which is on the screen");
    expect(rig.style.artWindow().front().contains(40), "with its art");
}

void aLetterAtATime() {
    Rig rig;
    expect(rig.style.leap(1) && rig.style.focusIndex() == 1, "from the digits to A");
    expect(rig.style.leap(1) && rig.style.focusIndex() == 11, "to B");
    rig.move(Direction::Down);
    expect(rig.style.leap(-1) && rig.style.focusIndex() == 11, "back to B's first");
    expect(rig.style.leap(-1) && rig.style.focusIndex() == 1, "and to A's");
    rig.style.leap(1);
    rig.style.leap(1);
    expect(rig.style.focusIndex() == 21 && !rig.style.leap(1), "C is the last");
    ui::HomeStyle::Places recent = places();
    recent.byName = false;
    rig.style.setPlaces(recent);
    expect(rig.style.leap(-1) && rig.style.focusIndex() == 5, "a screenful in another order");
}

void leftOfTheNamesIsTheGuideMenu() {
    Rig rig;
    expect(rig.style.menuAtLeft(), "nothing of its own is left of the names");
    rig.move(Direction::Right);
    expect(!rig.style.menuAtLeft(), "the names are left of the page");
}

void upReachesTheHeader() {
    Rig rig;
    rig.move(Direction::Up);
    expect(rig.press() == Kind::Guide && rig.style.menuAtLeft(),
           "the place's name opens the Guide menu");
    rig.move(Direction::Right);
    expect(rig.press() == Kind::Search, "the search beside it");
    rig.move(Direction::Down);
    expect(rig.press() == Kind::Play, "and down again");
}

void rightReachesThePage() {
    Rig rig;
    rig.tell(2);
    rig.move(Direction::Right);
    expect(rig.press() == Kind::Play, "Play first");
    rig.move(Direction::Right);
    expect(rig.press() == Kind::GameSettings, "then its settings");
    rig.move(Direction::Right);
    expect(rig.press() == Kind::Favourite && !rig.move(Direction::Right), "and the star");
    rig.move(Direction::Down);
    expect(rig.press() == Kind::Version && rig.style.pressed().gameId == "version:0",
           "its other versions under them");
    rig.tell(0);
    expect(rig.press() == Kind::Play && rig.move(Direction::Down) && rig.style.focusIndex() == 1,
           "back on the names when they go");
}

void whatDoesNotFitIsOnTheGamesPage() {
    Rig rig;
    rig.tell(30);
    rig.move(Direction::Right);
    rig.move(Direction::Down);
    while (rig.move(Direction::Right)) {
    }
    expect(rig.press() == Kind::Details, "the last says how many more, and opens Details");
}

void thePageAsksForTheGame() {
    Rig rig;
    std::vector<ui::PageAsk> asked;
    const observe::Subscription watching = rig.style.asks().subscribe([&](const ui::PageAsk& ask) {
        asked.push_back(ask);
    });
    rig.move(Direction::Down);
    expect(asked.size() == 1 && asked[0].gameId == "steam:A game 0", "the one with the focus");
    rig.tiles.set(games());
    rig.style.shelfUpdated(1, false);
    expect(asked.size() == 2 && asked[1].gameId == asked[0].gameId, "and again after a change");
}

void thePointerShowsThenPlays() {
    Rig rig;
    const ui::Rect row = rig.style.layout().row(3, 0.0f);
    const auto spot = rig.style.at({row.centreX(), row.centreY()});
    expect(spot && spot->index == 3, "a name under the pointer");
    rig.style.focus(3);
    expect(rig.style.focusIndex() == 0 && rig.press() == Kind::Nothing, "lit, not shown");
    rig.style.pressFocused();
    expect(rig.style.focusIndex() == 3, "a press shows it");
    rig.style.focus(3);
    expect(rig.press() == Kind::Play, "the next plays it");
}

void aFingerScrollsTheNames() {
    Rig rig;
    rig.style.setTouch({.touching = true, .back = true});
    const ui::Rect row = rig.style.layout().row(2, 0.0f);
    const gpu2d::Point at{row.centreX(), row.centreY()};
    rig.style.holdAt(at);
    rig.style.drag({0.0f, -5.0f * rig.style.layout().pitch()});
    const auto under = rig.style.at(at);
    expect(under && under->index == 7 && rig.style.focusIndex() == 0,
           "they follow it, and the page stays");
    rig.style.release({0.0f, 0.0f});
    rig.move(Direction::Up);
    rig.move(Direction::Left);
    expect(rig.press() == Kind::Back, "Back is on the line for a finger");
}

void anEmptyPlaceLeavesTheControls() {
    Rig rig;
    rig.show({});
    expect(rig.press() == Kind::Nothing && !rig.move(Direction::Right) && !rig.style.leap(1),
           "nothing to play");
    expect(rig.style.asks().get().gameId.empty(), "nor to ask of");
    expect(rig.style.menuAtLeft() && rig.move(Direction::Up) && rig.press() == Kind::Guide,
           "another place can be chosen");
}

void aFoldersPageIsItsGames() {
    Rig rig;
    library::RowedShelf shelf;
    const library::Console arcade{.system = "arcade", .label = "Arcade", .games = 12};
    shelf.items.emplace_back(arcade);
    shelf.items.emplace_back(named("Hades"));
    rig.show(std::move(shelf));
    expect(rig.style.asks().get().folder == library::Folder{arcade},
           "the page asks for the folder");
    ui::GamePageFacts next{.folder = library::Folder{arcade}};
    for (int i = 0; i < 30; ++i) {
        next.inside.push_back({.gameId = "rom:" + std::to_string(i), .title = "Game"});
    }
    rig.facts.set(next);
    rig.frame();
    expect(rig.press() == Kind::Tile, "A on its name opens it");
    expect(rig.move(Direction::Right) && rig.press() == Kind::Inside &&
               rig.style.pressed().gameId == "rom:0" && rig.style.pressed().folder,
           "right of the names is its first game");
    expect(rig.move(Direction::Right) && rig.style.pressed().gameId == "rom:1", "then the next");
    expect(rig.move(Direction::Up) && rig.press() == Kind::Tile, "Open is over them");
    expect(rig.move(Direction::Down) && rig.style.pressed().gameId == "rom:1", "and back down");
    while (rig.move(Direction::Down)) {
    }
    const int low = std::stoi(rig.style.pressed().gameId.substr(4));
    expect(low > 20 && low < 30, "down to the last row");
    while (rig.press() == Kind::Inside && rig.move(Direction::Left)) {
    }
    expect(rig.press() == Kind::Tile && !rig.move(Direction::Left), "left goes back to the names");
    rig.move(Direction::Down);
    expect(rig.press() == Kind::Play && rig.move(Direction::Right) && rig.press() == Kind::Play,
           "a game's page is as it was");
}

void aTallWindowHasThePageOverTheNames() {
    Rig rig{800, 1280};
    rig.move(Direction::Up);
    rig.move(Direction::Up);
    expect(rig.press() == Kind::Play && rig.style.pressed().kind == Kind::Play,
           "the page's buttons over the header");
    rig.move(Direction::Right);
    expect(rig.press() == Kind::Details, "Details where nothing said it has settings");
    rig.move(Direction::Down);
    expect(rig.press() == Kind::Play && rig.move(Direction::Down) && rig.style.focusIndex() == 1,
           "and down to the names");
}

void thePageSaysWhatIsKnown() {
    library::Game game = named("Hades");
    game.developer = "Supergiant Games";
    game.releaseYear = 2020;
    game.updateAvailable = true;
    ui::Tile tile;
    tile.item = game;
    const std::vector<ui::ShowcaseFact> facts = ui::splitFacts(tile);
    expect(facts.size() == 4 && facts[0].text == "Supergiant Games" && facts[1].text == "2020" &&
               facts[2].text == "Steam" && facts[3].text == "Update available",
           "who made it, when, where it is from, what stands in its way");
    const auto when = std::chrono::system_clock::now();
    expect(ui::splitStats(tile, {}, when).size() == 1, "no box for what is not known");
    const std::vector<ui::PageStat> stats =
        ui::splitStats(tile, {.size = "11.2 GB", .saves = std::string{}}, when);
    expect(stats.size() == 3 && stats[1].value == "11.2 GB" && stats[2].value.empty(),
           "a box waits for what is being found out");
}

void aVersionSaysHowItDiffers() {
    const library::Game shown = named("Doom");
    library::Game same = shown;
    same.id = "gog:doom";
    same.source = library::Source::Gog;
    same.installed = false;
    expect(ui::pageVersionOf(same, shown, "GOG").note == "Not installed", "another store's copy");
    library::Game other = named("Doom 64");
    other.releaseYear = 1997;
    const ui::PageVersion edition = ui::pageVersionOf(other, shown, "Steam");
    expect(edition.name == "Doom 64" && edition.note == "Steam, 1997", "another edition");
}

} // namespace

int main() try {
    theDpadGoesDownTheNames();
    aLetterAtATime();
    leftOfTheNamesIsTheGuideMenu();
    upReachesTheHeader();
    rightReachesThePage();
    whatDoesNotFitIsOnTheGamesPage();
    thePageAsksForTheGame();
    thePointerShowsThenPlays();
    aFingerScrollsTheNames();
    anEmptyPlaceLeavesTheControls();
    aFoldersPageIsItsGames();
    aTallWindowHasThePageOverTheNames();
    thePageSaysWhatIsKnown();
    aVersionSaysHowItDiffers();
    std::printf("split: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
