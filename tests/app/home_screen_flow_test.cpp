// Home at the bottom of the navigator, driven as the shell drives it: the D-pad moves the grid's
// focus, the wheel and a page arrow turn its pages, LB and RB step the dock in the chrome, A and Y
// reach the app's hooks for the focused tile, a click on a tile focuses and opens it, a right
// click asks for its menu, a click on a breadcrumb reaches the top bar's hook, Back stays on
// Home, and an empty shelf shows the spinner while the library loads.
#include "home_screen.hpp"

#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"
#include "ui/home_dock.hpp"
#include "ui/home_grid.hpp"
#include "ui/hud.hpp"
#include "ui/showcase.hpp"
#include "ui/top_bar_chrome.hpp"

namespace {

using namespace opensu;
using gpu2d::ui::Action;
using gpu2d::ui::PointerEvent;
using gpu2d::ui::PointerKind;
using opensu::test::expect;

constexpr float width = 1280.0f;
constexpr float height = 800.0f;
constexpr float dp = 1.5f;

std::vector<library::ShelfItem> shelf() {
    std::vector<library::ShelfItem> items;
    items.emplace_back(library::Console{.system = "gb", .label = "Game Boy", .games = 3});
    for (int i = 1; i < 30; ++i) {
        library::Game game;
        game.id = "rom:" + std::to_string(i);
        game.title = "Game " + std::to_string(i);
        game.installed = true;
        items.emplace_back(std::move(game));
    }
    return items;
}

/// The title of shelf entry `index`.
std::string titleAt(std::size_t index) {
    return index == 0 ? "Game Boy" : "Game " + std::to_string(index);
}

gpu2d::Point centre(const ui::Rect& rect) {
    return gpu2d::Point{rect.centreX(), rect.centreY()};
}

struct Rig {
    test::InterfaceRig ui;
    /// The grid's own face and icons, which a layout never draws with.
    ui::InterfaceText face{"."};
    gpu2d::ImageLoader images;
    ui::IconAtlas icons{".", images};
    input::Prompts prompts;
    ui::ConsoleArt consoleArt{icons, images};
    ui::ShelfTiles tiles{images};
    ui::HomeGrid grid{config::HomeMode::Pages, tiles, face, icons, consoleArt};
    ui::ScriptArt scriptArt;
    ui::Showcase showcase{tiles, ui.text, icons, consoleArt, images, scriptArt, prompts};
    /// The style in force.
    ui::HomeStyle* style{&grid};
    ui::Hud hud{prompts, ui.text, icons, scriptArt};
    ui::TopBarChrome topBar{hud};
    ui::HomeDock dock{prompts, ui.text, icons};
    std::vector<std::string> calls;
    ui::HomeGrid::Clock::time_point now{};

    Rig() {
        hud.setSize({.width = static_cast<int>(width),
                     .height = static_cast<int>(height),
                     .dp = dp,
                     .displayDp = 1.0f,
                     .safe = {}});
        hud.setTrail(ui::Trail{
            ui::Crumb{"Home", ui::CrumbKind::Section, library::Tab{library::Section::Home}},
            ui::Crumb{"Game Boy", ui::CrumbKind::Folder}});
        grid.setFrame(ui::HomeGrid::Frame{.width = static_cast<int>(width),
                                          .height = static_cast<int>(height),
                                          .dp = dp,
                                          .topInset = hud.topInset(),
                                          .bottomInset = hud.bottomInset(),
                                          .slop = 8.0f * dp,
                                          .flingSeconds = 0.25f,
                                          .fingerDp = dp});
        show(shelf());
        topBar.setHooks(ui::TopBarChrome::Hooks{.crumb =
                                                    [this](std::size_t index) {
                                                        calls.push_back("crumb " +
                                                                        std::to_string(index));
                                                    },
                                                .launcher = {},
                                                .button = {}});
        topBar.setLive(ui::TopBarChrome::Live{.crumbs = true, .launchers = false});
        dock.onChoose([this](const library::Tab& tab) {
            calls.push_back("section " + library::key(tab));
            dock.setSection(tab, true);
        });
        ui.navigator.addChrome(topBar);
        ui.navigator.addChrome(dock);
        ui.navigator.setRoot(std::make_unique<app::HomeScreen>(
            [this]() -> ui::HomeStyle& {
                return *style;
            },
            app::HomeScreen::Hooks{.inGame =
                                       [] {
                                           return false;
                                       },
                                   .press =
                                       [this] {
                                           calls.push_back(
                                               (grid.focusedFolder() ? "open " : "details ") +
                                               grid.focusedTitle());
                                       },
                                   .flatten =
                                       [this] {
                                           calls.emplace_back("flatten");
                                       },
                                   .layout =
                                       [this] {
                                           calls.emplace_back("layout");
                                       },
                                   .options =
                                       [this] {
                                           calls.push_back("menu " + grid.focusedTitle());
                                       },
                                   .search =
                                       [this] {
                                           calls.emplace_back("search");
                                       },
                                   .back =
                                       [this] {
                                           calls.push_back("back");
                                       },
                                   .turn =
                                       [this](int by) {
                                           calls.push_back("turn " + std::to_string(by));
                                       }}));
        frame();
    }

    void frame() {
        dock.setFrame(ui::HomeDock::Frame{.width = width,
                                          .height = height,
                                          .dp = dp,
                                          .shown = !style->drawsBars(),
                                          .live = !style->drawsBars()});
        ui.viewport = gpu2d::Rect{0.0f, 0.0f, width, height};
        ui.frame(0.5);
    }

    void point(PointerKind kind, gpu2d::Point at, float wheel = 0.0f) {
        ui.navigator.pointer(PointerEvent{kind, at, wheel});
        frame();
    }

    /// Replaces the shelf, from its first tile.
    void show(std::vector<library::ShelfItem> items) {
        tiles.set(library::RowedShelf{.items = std::move(items), .rows = {}});
        grid.shelfSet(0);
    }

    [[nodiscard]] ui::Rect tile(std::size_t index) const {
        const ui::HomeLayout& layout = grid.layout();
        return layout.canvasRect(index, layout.pageScroll(grid.page()));
    }

    [[nodiscard]] std::string last() const {
        return calls.empty() ? std::string{} : calls.back();
    }
};

void theDpadMovesAcrossTiles() {
    Rig rig;
    expect(rig.ui.navigator.atRoot() && rig.ui.navigator.focused() == app::HomeScreen::tilesId,
           "Home is the root and its grid holds the focus");
    const ui::GridCell start = rig.grid.layout().cellOf(rig.grid.focusIndex());
    rig.ui.navigator.act(Action::Right);
    const ui::GridCell right = rig.grid.layout().cellOf(rig.grid.focusIndex());
    expect(right.left == start.left + 1 && right.top == start.top, "Right moves one column along");
    rig.ui.navigator.act(Action::Down);
    const ui::GridCell down = rig.grid.layout().cellOf(rig.grid.focusIndex());
    expect(down.top == right.top + 1 && down.left == right.left, "Down moves one row down");
    rig.ui.navigator.act(Action::Up);
    rig.ui.navigator.act(Action::Left);
    expect(rig.grid.focusIndex() == 0 && rig.ui.navigator.focused() == app::HomeScreen::tilesId,
           "and back, the focus never leaving the grid");
}

void theWheelAndAnArrowTurnPages() {
    Rig rig;
    expect(rig.grid.pageCount() > 1 && rig.grid.page() == 0, "the shelf fills more than a page");
    rig.point(PointerKind::Wheel, centre(rig.tile(0)), -1.0f);
    expect(rig.grid.page() == 1 && rig.grid.layout().pageOf(rig.grid.focusIndex()) == 1,
           "a wheel notch towards the player turns to the next page, the focus with it");
    rig.point(PointerKind::Wheel, centre(rig.tile(rig.grid.focusIndex())), 1.0f);
    expect(rig.grid.page() == 0, "and away turns back");
    const ui::PageArrows arrows = rig.grid.layout().pageArrows(rig.grid.page());
    rig.point(PointerKind::Press, centre(test::need(arrows.next, "the first page's next arrow")));
    expect(rig.grid.page() == 1 && rig.calls.empty(), "a click on it turns the page, opening none");
}

void aSetPageTurnsAtItsEdges() {
    Rig rig;
    theme::InterfaceTheme tokens;
    tokens.home.columns = 4;
    tokens.home.fillRows = true;
    tokens.tiles.aspect = 1.5f;
    rig.grid.setTheme(tokens);
    // 30 tiles on pages of 12: the last page holds six, in a row and a half.
    expect(rig.grid.layout().setPage() && rig.grid.layout().pageCount() == 3,
           "the theme's page is laid out");
    rig.grid.focus(23);
    rig.ui.navigator.act(Action::Right);
    expect(rig.grid.page() == 2 && rig.grid.focusIndex() == 28,
           "Right off a row the next page lacks lands in its last row");
    auto under = rig.grid.at(centre(rig.tile(28)));
    expect(under && under->index != 28, "the page slides in, the last one still where it stood");
    rig.grid.settle();
    under = rig.grid.at(centre(rig.tile(28)));
    expect(under && under->index == 28, "and once it has, its tiles are under the pointer");
    rig.ui.navigator.act(Action::Left);
    expect(rig.grid.page() == 1 && rig.grid.focusIndex() == 19,
           "Left off the first column goes back a page, to the last tile of the row it is in");
    rig.grid.focus(29);
    rig.ui.navigator.act(Action::Right);
    expect(rig.grid.focusIndex() == 29, "the last tile has nothing after it");
    rig.grid.focus(0);
    rig.ui.navigator.act(Action::Left);
    expect(rig.grid.focusIndex() == 0 && rig.grid.page() == 0, "nor the first before it");
}

void theShouldersStepTheDock() {
    Rig rig;
    rig.ui.navigator.act(Action::NextTab);
    expect(rig.last() == "section library", "RB steps the dock to Library");
    rig.frame();
    rig.ui.navigator.act(Action::PreviousTab);
    expect(rig.last() == "section home", "LB steps back to Home");
    expect(rig.ui.navigator.focused() == app::HomeScreen::tilesId, "the grid keeps the focus");
}

void aStyleWithoutADockTurnsTheSectionsItself() {
    Rig rig;
    rig.showcase.setFrame(
        {.width = static_cast<int>(width), .height = static_cast<int>(height), .dp = dp});
    rig.showcase.shelfSet(0);
    rig.style = &rig.showcase;
    rig.frame();
    expect(rig.ui.navigator.focused() == app::HomeScreen::tilesId, "the tiles keep the focus");
    rig.ui.navigator.act(Action::Right);
    expect(rig.showcase.focusIndex() == 1 && rig.grid.focusIndex() == 0,
           "and the D-pad moves the style in force");
    rig.ui.navigator.act(Action::NextTab);
    expect(rig.last() == "turn 1", "RB goes to the next section");
    rig.ui.navigator.act(Action::PreviousTab);
    expect(rig.last() == "turn -1", "LB back");
}

void aAndYReachTheHooks() {
    Rig rig;
    rig.ui.navigator.act(Action::Accept);
    expect(rig.last() == "open Game Boy", "A on a console opens its folder");
    rig.ui.navigator.act(Action::Right);
    const std::string game = titleAt(rig.grid.focusIndex());
    rig.ui.navigator.act(Action::Accept);
    expect(rig.last() == "details " + game, "A on a game opens its details");
    rig.ui.navigator.act(Action::Tertiary);
    expect(rig.last() == "search", "Y opens the search");
    rig.ui.navigator.act(Action::Menu);
    expect(rig.last() == "menu " + game, "Start asks for its menu");
    rig.ui.navigator.act(Action::Options);
    expect(rig.last() == "layout", "Select opens the page's layout");
    rig.ui.navigator.act(Action::Secondary);
    expect(rig.last() == "flatten", "X shows the page without its folders");
    rig.ui.navigator.act(Action::Back);
    expect(rig.last() == "back" && rig.ui.navigator.atRoot(), "Back backs out, staying on Home");
}

void thePointerFocusesAndOpensTiles() {
    Rig rig;
    rig.point(PointerKind::Move, centre(rig.tile(2)));
    expect(rig.grid.focusIndex() == 2 && rig.calls.empty(), "moving onto a tile focuses it");
    rig.point(PointerKind::Press, centre(rig.tile(3)));
    expect(rig.grid.focusIndex() == 3 && rig.last() == "details " + titleAt(3),
           "a click on a tile focuses and opens it");
    rig.point(PointerKind::Context, centre(rig.tile(4)));
    expect(rig.grid.focusIndex() == 4 && rig.last() == "menu " + titleAt(4),
           "a right click on one asks for its menu");
}

void aClickOnACrumbReachesTheTopBar() {
    Rig rig;
    const std::vector<ui::Rect> crumbs = rig.hud.crumbCells();
    expect(crumbs.size() == 2, "the trail shows two levels");
    rig.point(PointerKind::Move, centre(crumbs[0]));
    expect(rig.topBar.view().hovered == "topbar/crumb/0" && rig.grid.focusIndex() == 0,
           "the pointer lights the level, not a tile under it");
    rig.point(PointerKind::Press, centre(crumbs[0]));
    expect(rig.last() == "crumb 0", "a click on it goes back to it");
}

void theTouchButtonsFillTheRowAndKeepAFingersRoom() {
    Rig rig;
    rig.hud.setTouchButtons(ui::Hud::TouchButtons{.back = true, .menu = true, .prompts = true});
    rig.topBar.setLive(ui::TopBarChrome::Live{.crumbs = true, .launchers = false, .buttons = true});
    const ui::Rect crumb = rig.hud.crumbCells().front();
    for (const ui::TouchButton button : {ui::TouchButton::Back, ui::TouchButton::Menu}) {
        const ui::Hud::TouchButtonCell cell =
            rig.hud.touchButtonCell(button).value_or(ui::Hud::TouchButtonCell{});
        expect(cell.body.height == crumb.height && cell.body.y == crumb.y,
               "the circle is the trail's height, on its row");
        expect(cell.body.width == cell.body.height, "and round");
        expect(cell.hit.width == ui::touchButtonDp * dp && cell.hit.height == cell.hit.width,
               "the hit stays a finger's size");
        expect(cell.hit.centreX() == cell.body.centreX() &&
                   cell.hit.centreY() == cell.body.centreY(),
               "around what is drawn");
    }
    const ui::Rect hit =
        rig.hud.touchButtonCell(ui::TouchButton::Back).value_or(ui::Hud::TouchButtonCell{}).hit;
    expect(hit.right() < crumb.x, "the trail stands clear of the button's hit");
    rig.frame();
    rig.point(PointerKind::Move, gpu2d::Point{hit.x + 1.0f, hit.y + 1.0f});
    expect(rig.topBar.view().hovered == "topbar/back", "a finger off the circle still takes it");
}

} // namespace

void thePromptsStandSideBySide() {
    Rig rig;
    rig.hud.setHints(ui::HintContext{.select = true,
                                     .details = true,
                                     .menu = true,
                                     .search = true,
                                     .layout = true,
                                     .flatten = true,
                                     .pad = true});
    for (const bool finger : {false, true}) {
        rig.hud.setTouchButtons(
            ui::Hud::TouchButtons{.back = false, .menu = finger, .prompts = finger});
        const std::vector<ui::Hud::PromptCell> cells = rig.hud.promptCells();
        expect(cells.size() == 5, "Search, Flat and Layout, then Details and Menu");
        for (const ui::Hud::PromptCell& cell : cells) {
            expect(cell.hit.y == cells.front().hit.y && cell.hit.height == cells.front().hit.height,
                   "both corners are one row");
            expect(cell.hit.y >= height - rig.hud.bottomInset(), "under the tiles");
        }
        for (std::size_t at = 1; at < cells.size(); ++at) {
            expect(cells[at].hit.x >= cells[at - 1].hit.right() - 0.01f, "each beside the last");
        }
    }
}

void thePromptsStandClearOfTheClock() {
    Rig rig;
    opensu::theme::InterfaceTheme bar;
    bar.home.clockBar = true;
    rig.hud.setTheme(bar);
    expect(!rig.hud.clockBesideDock(), "the prompts reach beside the dock, so it moves over them");
    rig.hud.setSize({.width = 3840, .height = 1080, .dp = dp, .displayDp = 1.0f, .safe = {}});
    expect(rig.hud.clockBesideDock(), "a wide screen has room for both");
}

/// A finger's swipe `by` pixels across, let go at `speed`, `after` the last thing the grid did.
void swipe(Rig& rig, float by, float speed, std::chrono::milliseconds after) {
    rig.now += after;
    rig.grid.tick(rig.now);
    constexpr int steps = 10;
    for (int step = 0; step < steps; ++step) {
        rig.grid.drag(gpu2d::Point{by / steps, 0.0f});
    }
    rig.grid.release(gpu2d::Point{speed, 0.0f});
}

void aSwipeTurnsOnePageTheWayItGoes() {
    using std::chrono::milliseconds;
    // A pause between swipes, a swipe while the page still slides, and one right behind the last.
    for (const milliseconds after : {milliseconds{1000}, milliseconds{120}, milliseconds{0}}) {
        Rig rig;
        std::vector<library::ShelfItem> many;
        while (many.size() < 100) {
            for (library::ShelfItem& item : shelf()) {
                many.push_back(std::move(item));
            }
        }
        rig.show(std::move(many));
        expect(rig.grid.pageCount() >= 4, "four pages to swipe through");
        for (int page = 1; page <= 3; ++page) {
            swipe(rig, -0.25f * width, -900.0f, after);
            expect(rig.grid.page() == page, "a swipe to the left shows the next page");
        }
        for (int page = 2; page >= 0; --page) {
            swipe(rig, 0.25f * width, 900.0f, after);
            expect(rig.grid.page() == page, "one to the right the page before");
        }
        swipe(rig, 0.25f * width, 900.0f, after);
        expect(rig.grid.page() == 0, "nothing stands before the first");
        swipe(rig, -0.25f * width, -900.0f, after);
        expect(rig.grid.page() == 1, "and a swipe against the edge leaves the next one whole");
        swipe(rig, -0.3f * width, 900.0f, milliseconds{1000});
        expect(rig.grid.page() == 1, "a finger thrown back lets the page stay");
    }
}

void anEmptyShelfSpinsWhileTheLibraryLoads() {
    Rig rig;
    rig.tiles.setLibraryLoading(true);
    expect(!rig.tiles.showsLibraryLoading(), "a shelf with tiles shows them, not the spinner");
    rig.show({});
    rig.frame();
    expect(rig.tiles.showsLibraryLoading() && rig.grid.pillTitle().empty(),
           "an empty shelf while a store still lists shows the spinner and no heading");
    rig.tiles.setLibraryLoading(false);
    expect(!rig.tiles.showsLibraryLoading() && rig.grid.pillTitle() == "Nothing here yet",
           "once every store has listed, an empty shelf says it has nothing");
    rig.tiles.setLibraryLoading(true);
    rig.show(shelf());
    expect(!rig.tiles.showsLibraryLoading(), "the spinner goes as the first tiles arrive");
}

int main() try {
    theDpadMovesAcrossTiles();
    theWheelAndAnArrowTurnPages();
    aSetPageTurnsAtItsEdges();
    theShouldersStepTheDock();
    aStyleWithoutADockTurnsTheSectionsItself();
    aAndYReachTheHooks();
    thePointerFocusesAndOpensTiles();
    aClickOnACrumbReachesTheTopBar();
    theTouchButtonsFillTheRowAndKeepAFingersRoom();
    thePromptsStandSideBySide();
    aSwipeTurnsOnePageTheWayItGoes();
    thePromptsStandClearOfTheClock();
    anEmptyShelfSpinsWhileTheLibraryLoads();
    std::printf("home screen flow: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
