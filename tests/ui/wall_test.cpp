// Wall's focus: through the covers, into the sidebar and its groups and up to the line; what a
// press does on each; the pointer and a finger; and what the sidebar and the line say.
#include "wall.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu;
using namespace std::chrono_literals;
using gpu2d::ui::Direction;
using opensu::test::expect;
using Kind = ui::HomeStyle::Press::Kind;
using library::Section;

library::RowedShelf games(int count) {
    library::RowedShelf shelf;
    for (int i = 0; i < count; ++i) {
        library::Game made;
        made.id = "steam:" + std::to_string(i);
        made.title = "Game " + std::to_string(i);
        made.source = library::Source::Steam;
        made.installed = true;
        shelf.items.emplace_back(std::move(made));
    }
    return shelf;
}

library::Folder steam() {
    return library::Launcher{.source = library::Source::Steam, .games = 1062};
}

library::Folder gameBoy() {
    return library::Console{.system = "gb", .label = "Game Boy", .games = 3};
}

ui::HomeStyle::Places places() {
    return {.folders = {library::FolderTile{.id = "favourites", .name = "Favourites", .games = 4},
                        library::FolderTile{.id = "party", .name = "Party", .icon = "people"},
                        steam(), library::Launcher{.source = library::Source::Gog, .games = 9},
                        gameBoy()},
            .open = {},
            .sort = "Recently played"};
}

struct Rig {
    test::FakeInterfaceText text;
    gpu2d::ImageLoader images;
    ui::IconAtlas icons{".", images};
    ui::ConsoleArt consoleArt{icons, images};
    ui::ShelfTiles tiles{images};
    ui::Wall style{tiles, text, icons, consoleArt, images};
    ui::HomeStyle::Clock::time_point now{ui::HomeStyle::Clock::now()};

    explicit Rig(int count = 40, int width = 1280, int height = 800) {
        style.setFrame({.width = width, .height = height, .dp = 1.5f, .flingSeconds = 0.3f});
        style.setTabs(
            {{.tab = {Section::Home}, .label = "Home"},
             {.tab = {Section::Library}, .label = "Library"},
             {.tab = {Section::Folder, "favourites"}, .icon = "star", .label = "Favourites"}});
        style.setPlaces(places());
        style.setSection({Section::Library});
        style.setTrail({{.label = "Library", .tab = {Section::Library}}});
        style.setStatus({.clock = "18:40", .battery = {}});
        show(count);
    }

    void show(int count) {
        tiles.set(games(count));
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
    /// Down the sidebar until A would do `kind` there.
    void downTo(Kind kind) {
        while (style.pressed().kind != kind) {
            expect(move(Direction::Down), "the sidebar has it");
        }
    }
    [[nodiscard]] std::optional<gpu2d::Point> spot(std::size_t index) const {
        for (int y = 1; y < 800; y += 5) {
            for (int x = 1; x < 1280; x += 5) {
                const gpu2d::Point at{static_cast<float>(x), static_cast<float>(y)};
                if (const auto under = style.at(at); under && under->index == index) {
                    return at;
                }
            }
        }
        return std::nullopt;
    }
};

void theDpadMovesThroughTheCovers() {
    Rig rig;
    expect(rig.style.focusIndex() == 0 && rig.style.pressed().kind == Kind::Tile,
           "the first cover has the focus, and A opens it");
    for (int i = 0; i < 6; ++i) {
        rig.move(Direction::Right);
    }
    expect(rig.style.focusIndex() == 6 && !rig.move(Direction::Right), "a row ends at its last");
    rig.move(Direction::Down);
    expect(rig.style.focusIndex() == 13, "straight down");
    for (int i = 0; i < 4; ++i) {
        rig.move(Direction::Down);
    }
    expect(rig.style.focusIndex() == 39 && !rig.move(Direction::Down),
           "a short last row is entered at its last");
    rig.move(Direction::Up);
    expect(rig.style.focusIndex() == 32, "and up again");
    expect(rig.style.artWindow().front().contains(32), "the art follows the scroll");
}

void leftOpensTheSidebar() {
    Rig rig;
    rig.move(Direction::Down);
    rig.move(Direction::Left);
    expect(rig.style.pressed().kind == Kind::Nothing, "on the place shown, which is there already");
    rig.style.pressFocused();
    rig.frame();
    expect(rig.style.pressed().kind == Kind::Tile && rig.style.focusIndex() == 7,
           "A there goes back to the covers");
    rig.move(Direction::Left);
    rig.move(Direction::Up);
    expect(rig.style.pressed().tab.section == Section::Home, "Home above Library");
    rig.move(Direction::Down);
    rig.move(Direction::Down);
    expect(rig.style.pressed().tab.folder == "favourites", "a folder that is a tab once, as one");
    rig.move(Direction::Down);
    const ui::HomeStyle::Press party = rig.style.pressed();
    expect(party.kind == Kind::Folder && party.folder && library::name(*party.folder) == "Party",
           "then the other folders");
    rig.downTo(Kind::Settings);
    expect(!rig.move(Direction::Down), "Settings is the last");
    expect(rig.style.back() && !rig.style.back() && rig.style.focusIndex() == 7,
           "Back closes it, once");
}

void aGroupOpensInPlace() {
    Rig rig;
    rig.move(Direction::Left);
    for (int i = 0; i < 3; ++i) {
        rig.move(Direction::Down);
    }
    expect(rig.style.pressed().kind == Kind::Nothing, "the consoles stand under one entry");
    rig.move(Direction::Down);
    rig.style.pressFocused();
    rig.frame();
    rig.move(Direction::Down);
    const ui::HomeStyle::Press store = rig.style.pressed();
    expect(store.kind == Kind::Folder && store.folder &&
               library::key(*store.folder) == library::key(steam()),
           "A on the stores shows them under it");
    rig.move(Direction::Up);
    rig.style.pressFocused();
    rig.frame();
    rig.move(Direction::Down);
    expect(rig.style.pressed().kind == Kind::Settings, "and again hides them");
}

void theSidebarOpensOnTheFolderShown() {
    Rig rig;
    ui::HomeStyle::Places within = places();
    within.open = {gameBoy()};
    rig.style.setPlaces(within);
    rig.show(3);
    rig.move(Direction::Left);
    expect(rig.style.pressed().kind == Kind::Nothing, "on the console open now");
    rig.move(Direction::Up);
    expect(rig.style.pressed().kind == Kind::Nothing, "under the consoles");
    rig.move(Direction::Up);
    rig.move(Direction::Up);
    rig.move(Direction::Up);
    expect(rig.style.pressed().kind == Kind::Tab, "and Library leads out of it");
    rig.style.setTrail({{.label = "Library", .tab = {Section::Library}},
                        {.label = "Search \"had\"", .kind = ui::CrumbKind::Search}});
    rig.style.setPlaces(places());
    rig.style.shelfSet(0);
    rig.move(Direction::Left);
    expect(rig.style.pressed().kind == Kind::Tab, "from a search's results too");
}

void upReachesTheLine() {
    Rig rig;
    rig.move(Direction::Right);
    rig.move(Direction::Up);
    expect(rig.style.pressed().kind == Kind::Search, "Up from the first row is on the search");
    rig.move(Direction::Right);
    expect(rig.style.pressed().kind == Kind::Sort && !rig.move(Direction::Right), "then the sort");
    rig.move(Direction::Down);
    expect(rig.style.focusIndex() == 1 && rig.style.pressed().kind == Kind::Tile,
           "Down goes back to the cover");
}

void aNewShelfTakesTheFocus() {
    Rig rig;
    rig.move(Direction::Left);
    rig.style.setSection({Section::Home});
    rig.show(5);
    expect(rig.style.pressed().kind == Kind::Tile && rig.style.focusIndex() == 0,
           "a place chosen closes the sidebar on its first cover");
    rig.move(Direction::Left);
    rig.style.shelfUpdated(0, false);
    expect(rig.style.back(), "a refresh leaves the sidebar open");
}

void anEmptyShelfLeavesTheControls() {
    Rig rig{0};
    expect(rig.style.pressed().kind == Kind::Nothing && !rig.move(Direction::Down) &&
               !rig.move(Direction::Right),
           "nothing to press or move to among no covers");
    expect(rig.move(Direction::Up) && rig.style.pressed().kind == Kind::Search,
           "the line is there");
    rig.move(Direction::Left);
    expect(rig.style.back(), "and the sidebar left of it");
}

void aNarrowWindowOpensTheSidebarFromTheLine() {
    Rig rig{40, 540, 800};
    expect(rig.style.layout().narrow() && rig.style.layout().columns() == 3, "three across");
    rig.move(Direction::Up);
    rig.move(Direction::Left);
    expect(rig.style.pressed().kind == Kind::Nothing, "left of the search is the sidebar's button");
    rig.style.pressFocused();
    rig.frame();
    rig.move(Direction::Up);
    expect(rig.style.pressed().tab.section == Section::Home &&
               rig.style.pressed().kind == Kind::Tab,
           "which opens it");
}

void thePointerReachesEverySpot() {
    Rig rig;
    const std::size_t count = rig.tiles.tiles().size();
    // The search, the sort, then Home, Library, Favourites, Party, the two groups and Settings.
    for (std::size_t index = count; index < count + 9; ++index) {
        expect(rig.spot(index).has_value(), "each control is under some point");
    }
    expect(rig.spot(8).has_value() && !rig.spot(count + 9), "and nothing past them");
    rig.style.focus(count + 2);
    expect(rig.style.pressed().tab.section == Section::Home, "a click on an icon goes there");
    expect(rig.style.isTile(0) && !rig.style.isTile(count), "only a tile has a menu of its own");
}

void aFingerClosesTheSidebarBesideIt() {
    Rig rig;
    rig.style.setTouch({.touching = true, .back = true});
    rig.style.setFinger(true);
    const std::size_t count = rig.tiles.tiles().size();
    rig.style.focus(count);
    expect(rig.style.pressed().kind == Kind::Back, "Back is first on the line for a finger");
    rig.style.focus(count + 3);
    rig.frame();
    rig.style.focus(5);
    expect(rig.style.pressed().kind == Kind::Nothing, "a press on the covers closes the sidebar");
    rig.frame();
    expect(rig.style.pressed().kind == Kind::Tile, "the next one opens the game");
}

void aDragScrollsTheCovers() {
    Rig rig;
    expect(rig.style.takesDrag({2.0f, 20.0f}) && !rig.style.takesDrag({20.0f, 2.0f}),
           "down is the covers' own");
    const float pitch = rig.style.layout().pitch();
    const gpu2d::Point at{400.0f, 400.0f};
    const auto before = rig.style.at(at);
    rig.style.holdAt(at);
    rig.style.drag({0.0f, -pitch});
    const auto after = rig.style.at(at);
    expect(before && after && after->index == before->index + 7, "they follow the finger");
    rig.style.release({0.0f, 100000.0f});
    rig.frame();
    const auto top = rig.style.at(at);
    expect(before && top && top->index == before->index, "thrown back they stop at the top");
}

void theLineSaysWhereTheGamesAreFrom() {
    const ui::Crumb library{.label = "Library", .tab = {Section::Library}};
    const auto every = ui::placeTitle({library});
    expect(every && every->place == "All games", "Library shows every game");
    const auto store = ui::placeTitle({library,
                                       {.label = "GOG", .kind = ui::CrumbKind::Folder},
                                       {.label = "Installed", .kind = ui::CrumbKind::Filter}});
    expect(store && store->place == "GOG" && store->filter == "Installed",
           "an open folder by its name, with what narrows it");
    expect(!ui::placeTitle({{.label = "Settings", .kind = ui::CrumbKind::Settings}}) &&
               !ui::placeTitle({}),
           "a page's own trail says nothing of the covers");
    expect(ui::groupedCount(7) == "7" && ui::groupedCount(1062) == "1,062" &&
               ui::groupedCount(1234567) == "1,234,567",
           "thousands parted");
}

void thePlacesFollowTheLibrary() {
    const std::vector<ui::HomePlace> all = ui::homePlaces({}, places(), true);
    const auto named = [&all](std::string_view label) {
        return std::ranges::find(all, label, &ui::HomePlace::label);
    };
    expect(named("Steam")->under == named("Stores")->id && named("Steam")->count == "1,062",
           "a store under the stores, with its games");
    expect(named("Game Boy")->under == named("Consoles")->id, "a console under the consoles");
    expect(named("Guide menu") != all.end() && named("Guide menu")->foot, "the Guide for a finger");
    const std::vector<ui::HomePlace> bare = ui::homePlaces({}, {}, false);
    expect(bare.size() == 1 && bare.front().press.kind == Kind::Settings,
           "no group without anything in it");
}

/// What shows a game's page follows the tiles: the shelf replaced, or a picture given to one.
void theTilesSayWhatChanged() {
    Rig rig;
    const std::uint64_t replaced = rig.tiles.replaced().get();
    const std::uint64_t pictured = rig.tiles.pictured().get();
    rig.tiles.setArtwork("steam:3", "/covers/3.png");
    expect(rig.tiles.pictured().get() != pictured && rig.tiles.replaced().get() == replaced &&
               rig.tiles.pictureOf("steam:3").first == "/covers/3.png" &&
               rig.tiles.pictureOf("steam:4").first.empty(),
           "a cover that lands is one tile's");
    static_cast<void>(rig.tiles.update(games(5), 0));
    expect(rig.tiles.replaced().get() != replaced, "an update replaces the entries");
}

} // namespace

int main() try {
    theDpadMovesThroughTheCovers();
    leftOpensTheSidebar();
    aGroupOpensInPlace();
    theSidebarOpensOnTheFolderShown();
    upReachesTheLine();
    aNewShelfTakesTheFocus();
    anEmptyShelfLeavesTheControls();
    aNarrowWindowOpensTheSidebarFromTheLine();
    thePointerReachesEverySpot();
    aFingerClosesTheSidebarBesideIt();
    aDragScrollsTheCovers();
    theLineSaysWhereTheGamesAreFrom();
    thePlacesFollowTheLibrary();
    theTilesSayWhatChanged();
    std::printf("wall: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
