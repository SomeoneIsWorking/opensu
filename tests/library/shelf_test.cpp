// Shelves: Home's installed games, Library's launchers, consoles and Add tile, a console's ROMs, a
// store's library and every game once, going in and back out and between sections; and the
// catalog's per-store status that the launcher badges read.
#include "library/shelf.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "library/catalog_loader.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::library::AddTile;
using opensu::library::Availability;
using opensu::library::Catalog;
using opensu::library::Console;
using opensu::library::Game;
using opensu::library::GameSlot;
using opensu::library::HomeChoices;
using opensu::library::Launcher;
using opensu::library::Place;
using opensu::library::PlaceKind;
using opensu::library::PlayerFolders;
using opensu::library::Section;
using opensu::library::ShelfBrowser;
using opensu::library::ShelfItem;
using opensu::library::Source;
using opensu::library::SourceStatus;

std::size_t cycleFrom(ShelfBrowser& browser, int delta, std::size_t focus) {
    browser.leave(focus);
    return browser.cycle(delta);
}

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

Game game(Source source, std::string id, std::string sourceId = {}, std::string title = {},
          bool installed = true) {
    Game out;
    out.source = source;
    out.id = std::move(id);
    out.title = title.empty() ? out.id : std::move(title);
    out.sourceId = std::move(sourceId);
    out.installed = installed;
    return out;
}

/// Hades is owned in all three stores and installed from Steam; Celeste in Steam (not installed)
/// and Epic (installed); Tunic in GOG only, not installed; one game is Steam's alone.
std::vector<Game> library() {
    return {game(Source::Steam, "steam:hades", "1", "Hades"),
            game(Source::Rom, "rom:ps2-a", "ps2"),
            game(Source::Rom, "rom:gc-a", "gc"),
            game(Source::Epic, "epic:celeste", "celeste", "Celeste", true),
            game(Source::Steam, "steam:solo", "3", "Only Steam"),
            game(Source::Rom, "rom:ps2-b", "ps2"),
            game(Source::Epic, "epic:hades", "hades", "HADES™", false),
            game(Source::Steam, "steam:celeste", "2", "Celeste", false),
            game(Source::Gog, "gog:hades", "hades", "Hades", false),
            game(Source::Gog, "gog:tunic", "tunic", "Tunic", false)};
}

std::vector<SourceStatus> allReady() {
    return {{Source::Steam, Availability::Ready, {}},
            {Source::Epic, Availability::Ready, {}},
            {Source::Gog, Availability::Ready, {}}};
}

const Console* consoleAt(const std::vector<ShelfItem>& shelf, std::size_t index) {
    return std::get_if<Console>(&shelf.at(index));
}

const Game* gameAt(const std::vector<ShelfItem>& shelf, std::size_t index) {
    return std::get_if<Game>(&shelf.at(index));
}

const Launcher* launcherAt(const std::vector<ShelfItem>& shelf, std::size_t index) {
    return std::get_if<Launcher>(&shelf.at(index));
}

std::string keyOf(const std::optional<opensu::library::Folder>& folder) {
    return folder ? opensu::library::key(*folder) : std::string{};
}

std::vector<Source> stores(std::initializer_list<Source> list) {
    return list;
}

void testHomeShelf() {
    const std::vector<ShelfItem> home =
        opensu::library::homeShelf(library(), {}, {}, {}, PlayerFolders{});
    // GameCube, PS2, then Hades (Steam), Celeste (Epic), Only Steam: the installed titles once.
    expect(home.size() == 5, "Home holds the consoles and the installed titles");
    expect(*consoleAt(home, 0) == Console{"gc", "GameCube", 1} &&
               *consoleAt(home, 1) == Console{"ps2", "PlayStation 2", 2},
           "every console with a ROM comes first, in Library's order");
    expect(gameAt(home, 2)->id == "steam:hades" && gameAt(home, 3)->id == "epic:celeste" &&
               gameAt(home, 4)->id == "steam:solo",
           "Home keeps each installed title as the copy installed here");
    expect(gameAt(home, 2)->ownedIn == stores({Source::Steam, Source::Gog, Source::Epic}),
           "an installed title lists every store that owns it");
    expect(std::ranges::none_of(home,
                                [](const ShelfItem& item) {
                                    const Game* rom = std::get_if<Game>(&item);
                                    return rom != nullptr && rom->source == Source::Rom;
                                }),
           "no ROM and no other folder is on Home");
    expect(opensu::library::homeShelf({}, {}, {}, {}, PlayerFolders{}).empty(),
           "nothing installed is an empty Home");
}

void testVersionsOnHome() {
    std::vector<Game> games{
        game(Source::Rom, "rom:ps2-x", "ps2", "X-Men Legends II - Rise of Apocalypse", false),
        game(Source::Own, "own:port", {}, "X-Men Legends II"),
    };
    HomeChoices choices;
    std::vector<ShelfItem> home =
        opensu::library::homeShelf(games, {}, {}, choices, PlayerFolders{});
    expect(home.size() == 2 && gameAt(home, 1) != nullptr && gameAt(home, 1)->id == "own:port",
           "a game with a ROM is on Home once, as its installed PC version");
    opensu::library::setOnHome(games, games[0], false, choices);
    home = opensu::library::homeShelf(games, {}, {}, choices, PlayerFolders{});
    expect(home.size() == 1, "taken off Home through its ROM, the game stays off");
}

Game onDesk(std::string id, std::string title, std::optional<std::size_t> home) {
    Game out = game(Source::Remote, std::move(id), {}, std::move(title));
    out.hostId = "desk";
    out.hostName = "Desk";
    out.remote.source = "steam";
    out.remote.home = home;
    return out;
}

void testPairedHomes() {
    const std::vector<Game> games{
        game(Source::Steam, "steam:hades", {}, "Hades"),
        onDesk("lan:desk:steam:2", "Tunic", 1),
        onDesk("lan:desk:steam:1", "Hades", 0),
        onDesk("lan:desk:steam:3", "Celeste", 2),
        onDesk("lan:desk:steam:4", "Off Home", std::nullopt),
    };
    const std::vector<SourceStatus> lan{{Source::Remote, Availability::Ready, {}}};
    const std::vector<ShelfItem> home =
        opensu::library::homeShelf(games, lan, {}, HomeChoices{}, PlayerFolders{});
    expect(home.size() == 4 && gameAt(home, 0)->id == "steam:hades",
           "this Home first, then Desk's");
    expect(launcherAt(home, 1) != nullptr && launcherAt(home, 1)->hostName == "Desk",
           "a paired " OPENSU_DISPLAY_NAME "'s Home opens with its launcher");
    expect(gameAt(home, 2)->title == "Tunic" && gameAt(home, 3)->title == "Celeste",
           "its games in its order, leaving out one shown already and one not on its Home");
    expect(opensu::library::homeShelf(games, {}, {}, HomeChoices{}, PlayerFolders{}).size() == 1,
           "with LAN off, no paired Home");
    expect(opensu::library::homeGameIds(games, HomeChoices{}) ==
               std::vector<std::string>{"steam:hades"},
           "another " OPENSU_DISPLAY_NAME " is told this Home's own versions");

    const ShelfItem tunic = *gameAt(home, 2);
    expect(opensu::library::onHome(games, tunic, HomeChoices{}) == true,
           "a game a paired Home shows here is on Home, not offered Add to Home");
    expect(opensu::library::onHome(games, games.at(4), HomeChoices{}) == false,
           "a paired game on no Home is off it");
    HomeChoices choices;
    opensu::library::setOnHome(games, tunic, false, choices);
    const std::vector<ShelfItem> without =
        opensu::library::homeShelf(games, lan, {}, choices, PlayerFolders{});
    expect(without.size() == 3 && gameAt(without, 2)->title == "Celeste" &&
               opensu::library::onHome(games, tunic, choices) == false,
           "taken off this Home, a paired Home's game leaves it");
}

void testPlayingOnHost() {
    std::vector<Game> games{onDesk("lan:desk:steam:1", "Hades", 0),
                            onDesk("lan:desk:steam:2", "Tunic", 1)};
    expect(opensu::library::playingOn(games, "desk") == nullptr, "Desk plays nothing");
    games[1].playingAs = {"ana"};
    const Game* playing = opensu::library::playingOn(games, "desk");
    expect(playing != nullptr && playing->title == "Tunic", "Desk plays Tunic");
    expect(opensu::library::playingOn(games, "room") == nullptr,
           "another " OPENSU_DISPLAY_NAME " plays nothing");
    const std::vector<SourceStatus> lan{{Source::Remote, Availability::Ready, {}}};
    const std::vector<ShelfItem> home =
        opensu::library::homeShelf(games, lan, {}, HomeChoices{}, PlayerFolders{});
    expect(launcherAt(home, 0) != nullptr && launcherAt(home, 0)->playing == "Tunic",
           "Desk's launcher says what plays there");
}

void testHomeChoices() {
    const std::vector<Game> games = library();
    HomeChoices choices;
    opensu::library::setOnHome(games, games.at(2), true, choices);
    opensu::library::setOnHome(games, Console{"gc", "GameCube", 1}, false, choices);
    opensu::library::setOnHome(games, games.at(9), true, choices);
    opensu::library::setOnHome(games, games.at(4), false, choices);
    const std::vector<ShelfItem> home =
        opensu::library::homeShelf(games, {}, {}, choices, PlayerFolders{});
    // PS2, then Hades, the GC ROM, Celeste, Tunic in the games' order; GameCube and Only Steam
    // taken off.
    expect(home.size() == 5 && consoleAt(home, 0) != nullptr &&
               consoleAt(home, 0)->system == "ps2" && gameAt(home, 1)->id == "steam:hades" &&
               gameAt(home, 2)->id == "rom:gc-a" && gameAt(home, 3)->id == "epic:celeste" &&
               gameAt(home, 4)->id == "gog:tunic",
           "consoles not taken off first, then added and installed games in the games' order");
    expect(opensu::library::onHome(games, Console{"gc", "GameCube", 1}, choices) == false &&
               opensu::library::onHome(games, Console{"ps2", "PlayStation 2", 2}, choices) == true,
           "a console taken off is off Home, one never touched is on it");
    expect(opensu::library::onHome(games, games.at(6), choices) == true,
           "a title's other copy is on Home with the title");
    expect(opensu::library::onHome(games, games.at(4), choices) == false &&
               opensu::library::onHome(games, games.at(5), choices) == false &&
               opensu::library::onHome(games, Place{}, choices) == std::nullopt,
           "a removed game, a ROM not added; Giveaways cannot be put on Home");
    opensu::library::setOnHome(games, games.at(4), true, choices);
    expect(choices.entries().size() == 3,
           "putting an installed game back forgets the choice, so it follows the default again");
    opensu::library::setOnHome(games, games.at(7), false, choices);
    expect(opensu::library::onHome(games, games.at(3), choices) == false,
           "taking a title's other copy off takes the title off");
}

/// The add tiles the shell passes: Add a game alone.
std::vector<AddTile> oneAdd() {
    return {AddTile{"add", "Add", "Stores, consoles, games"}};
}

void testLibraryOnHome() {
    const std::vector<Game> games = library();
    HomeChoices choices;
    const Launcher steam{Source::Steam, 3, true};
    expect(opensu::library::onHome(games, steam, choices) == false,
           "a store's library is off Home until the player adds it");
    opensu::library::setOnHome(games, steam, true, choices);
    const std::vector<ShelfItem> home =
        opensu::library::homeShelf(games, allReady(), {}, choices, PlayerFolders{});
    expect(launcherAt(home, 0) != nullptr && launcherAt(home, 0)->source == Source::Steam &&
               consoleAt(home, 1) != nullptr,
           "added, Steam's library stands first, in Library's order before the consoles");
    expect(opensu::library::onHome(games, steam, choices) == true, "and reads as on Home");
}

void testEmptyHome() {
    const std::vector<SourceStatus> listed{{Source::Rom, Availability::Ready, {}}};
    const std::vector<ShelfItem> empty =
        opensu::library::homeShelf({}, listed, oneAdd(), {}, PlayerFolders{});
    expect(empty.size() == 1 && std::get<AddTile>(empty.at(0)) == oneAdd().at(0),
           "a Home with nothing on it holds the add tiles");
    const std::vector<SourceStatus> loading{{Source::Steam, Availability::Loading, {}}};
    expect(opensu::library::homeShelf({}, loading, oneAdd(), {}, PlayerFolders{}).empty(),
           "but not while a store's first listing is still out");
    const std::vector<ShelfItem> home =
        opensu::library::homeShelf(library(), listed, oneAdd(), {}, PlayerFolders{});
    expect(home.size() == 5 &&
               std::ranges::none_of(home,
                                    [](const ShelfItem& item) {
                                        return std::holds_alternative<AddTile>(item);
                                    }),
           "a Home with a game leaves the add tiles to Library");
    const std::vector<Game> roms{game(Source::Rom, "rom:gc-a", "gc")};
    const std::vector<ShelfItem> romsOnly =
        opensu::library::homeShelf(roms, listed, oneAdd(), {}, PlayerFolders{});
    expect(romsOnly.size() == 1 && *consoleAt(romsOnly, 0) == Console{"gc", "GameCube", 1},
           "a folder of ROMs alone puts its console on Home in place of the add tiles");
    HomeChoices removed;
    opensu::library::setOnHome(roms, Console{"gc", "GameCube", 1}, false, removed);
    const std::vector<ShelfItem> bare =
        opensu::library::homeShelf(roms, listed, oneAdd(), removed, PlayerFolders{});
    expect(bare.size() == 1 && std::holds_alternative<AddTile>(bare.at(0)),
           "with that console taken off, Home holds the add tiles again");
}

void testLibraryShelf() {
    const std::vector<ShelfItem> shelf =
        opensu::library::libraryShelf(library(), allReady(), oneAdd(), PlayerFolders{});
    // Favourites, three launchers, Giveaways, two consoles, Add.
    expect(shelf.size() == 8, "Favourites, launchers, Giveaways, consoles and Add");
    expect(std::holds_alternative<opensu::library::FolderTile>(shelf.at(0)),
           "Favourites leads, as every top folder does");
    expect(*launcherAt(shelf, 1) == Launcher{Source::Steam, 3, true}, "Steam counts its games");
    expect(*launcherAt(shelf, 2) == Launcher{Source::Epic, 2, true}, "Epic follows Steam");
    expect(*launcherAt(shelf, 3) == Launcher{Source::Gog, 2, true}, "GOG follows Epic");
    expect(std::holds_alternative<Place>(shelf.at(4)), "Giveaways follows the stores");
    expect(*consoleAt(shelf, 5) == Console{"gc", "GameCube", 1}, "GameCube first, in system order");
    expect(*consoleAt(shelf, 6) == Console{"ps2", "PlayStation 2", 2}, "PS2 counts both ROMs");
    expect(std::holds_alternative<AddTile>(shelf.at(7)), "Add is last");
    expect(std::ranges::none_of(shelf,
                                [](const ShelfItem& item) {
                                    return std::holds_alternative<Game>(item);
                                }),
           "Library holds no game of its own");
}

void testLibraryLaunchers() {
    std::vector<SourceStatus> sources = allReady();
    sources[1].availability = Availability::Absent;
    sources[2].availability = Availability::Attention;
    const std::vector<ShelfItem> shelf =
        opensu::library::libraryShelf(library(), sources, oneAdd(), PlayerFolders{});
    expect(launcherAt(shelf, 1) != nullptr && launcherAt(shelf, 1)->source == Source::Steam &&
               (launcherAt(shelf, 2) == nullptr || launcherAt(shelf, 2)->source != Source::Gog),
           "a store that is not there or needs the player first has no tile");

    const std::vector<ShelfItem> bare =
        opensu::library::libraryShelf({}, {}, oneAdd(), PlayerFolders{});
    expect(bare.size() == 2 && std::holds_alternative<AddTile>(bare.at(1)),
           "nothing at all is Favourites and Add");
    const std::vector<AddTile> twoAdds{AddTile{"add-game", "Add a game", ""},
                                       AddTile{"add", "Add", ""}};
    const std::vector<ShelfItem> added =
        opensu::library::libraryShelf({}, {}, twoAdds, PlayerFolders{});
    expect(added.size() == 3 && std::get<AddTile>(added.at(1)) == twoAdds[0] &&
               std::get<AddTile>(added.at(2)) == twoAdds[1],
           "the add tiles stand in the order the shell gives them");

    const std::vector<ShelfItem> romsOnly = opensu::library::libraryShelf(
        {game(Source::Rom, "rom:gc-a", "gc")}, {{Source::Steam, Availability::Absent, {}}},
        oneAdd(), PlayerFolders{});
    expect(romsOnly.size() == 3 && consoleAt(romsOnly, 1) != nullptr &&
               std::holds_alternative<AddTile>(romsOnly.at(2)),
           "no stores, no launchers and no Giveaways");

    const std::vector<ShelfItem> signedOut = opensu::library::libraryShelf(
        {}, {{Source::Gog, Availability::Attention, "not signed in"}}, oneAdd(), PlayerFolders{});
    expect(signedOut.size() == 2 && std::holds_alternative<AddTile>(signedOut.at(1)),
           "a signed-out store has no tile and brings no Giveaways");

    const std::vector<ShelfItem> ownOnly = opensu::library::libraryShelf(
        {game(Source::Own, "own:1", "1", "Celeste", true)},
        {{Source::Own, Availability::Ready, {}}}, oneAdd(), PlayerFolders{});
    expect(ownOnly.size() == 3 && *launcherAt(ownOnly, 1) == Launcher{Source::Own, 1, true} &&
               std::holds_alternative<AddTile>(ownOnly.at(2)),
           "the player's own games are a launcher without Giveaways");
}

void testFriends() {
    const std::vector<ShelfItem> shelf = opensu::library::libraryShelf(
        {}, {{.source = Source::Steam, .friends = true}, {.source = Source::Epic}}, {},
        PlayerFolders{});
    expect(shelf.size() == 5 && std::get<Place>(shelf.at(3)).kind == PlaceKind::Giveaways &&
               std::get<Place>(shelf.at(4)).kind == PlaceKind::Friends,
           "a store that lists friends brings Friends, after Giveaways");
}

void testOwnKinds() {
    Game exe = game(Source::Own, "own:2", "2", "Fallout");
    exe.windowsInstall = true;
    Game lutris = game(Source::Own, "own:3", "3", "Diablo");
    lutris.winePrefix = "/prefixes/diablo";
    const std::vector<Game> games{game(Source::Own, "own:1", "1", "Celeste"), exe, lutris};
    const std::vector<ShelfItem> shelf = opensu::library::libraryShelf(
        games, {{Source::Own, Availability::Ready, {}}}, oneAdd(), PlayerFolders{});
    const Launcher* native = launcherAt(shelf, 1);
    const Launcher* wine = launcherAt(shelf, 2);
    expect(shelf.size() == 4 && native != nullptr && !native->wine && native->games == 1 &&
               wine != nullptr && wine->wine && wine->games == 2,
           "the player's own games split into this OS's and Windows' launchers");
    expect(opensu::library::key(opensu::library::Folder{*native}) == "launcher:own:native" &&
               opensu::library::key(opensu::library::Folder{*wine}) == "launcher:own:windows" &&
               opensu::library::name(opensu::library::Folder{*wine}) == "Windows",
           "each kind has its own key, and the Windows one its name");
    const std::vector<ShelfItem> inside = opensu::library::launcherShelf(games, *wine);
    expect(inside.size() == 2 && gameAt(inside, 0)->id == "own:2" &&
               gameAt(inside, 1)->id == "own:3",
           "the Windows launcher holds the .exe and the game in Lutris's Wine prefix");
    const std::vector<ShelfItem> onlyWine = opensu::library::libraryShelf(
        {exe}, {{Source::Own, Availability::Ready, {}}}, oneAdd(), PlayerFolders{});
    expect(onlyWine.size() == 3 && launcherAt(onlyWine, 1)->wine,
           "a kind with no games has no tile");

    const HomeChoices saved{{{"launcher:own", opensu::library::HomeChoice::Added}}};
    expect(opensu::library::onHome(games, *native, saved) == true &&
               opensu::library::onHome(games, *wine, saved) == true &&
               !saved.entries().contains("launcher:own"),
           "Your games put on Home before the split puts both kinds there");
    HomeChoices taken = saved;
    opensu::library::setOnHome(games, *wine, false, taken);
    expect(opensu::library::onHome(games, *wine, HomeChoices{taken.entries()}) == false,
           "taking one off stays off once read back");
    expect(opensu::library::homeShelf({game(Source::Own, "own:1", "1", "Celeste", true)}, {}, {},
                                      {}, PlayerFolders{})
                   .size() == 1,
           "an added game is on Home");
}

void testConsoleShelf() {
    const std::vector<ShelfItem> ps2 =
        opensu::library::consoleShelf(library(), Console{.system = "ps2"});
    expect(ps2.size() == 2 && gameAt(ps2, 0)->id == "rom:ps2-a" &&
               gameAt(ps2, 1)->id == "rom:ps2-b",
           "a console holds its own ROMs in catalog order");
    expect(gameAt(ps2, 0)->ownedIn.empty(), "a ROM shows no stores");
    expect(opensu::library::consoleShelf(library(), Console{.system = "n64"}).empty(),
           "no ROMs, empty shelf");
}

void testLauncherShelf() {
    const std::vector<ShelfItem> steam =
        opensu::library::launcherShelf(library(), Launcher{Source::Steam});
    expect(steam.size() == 3 && gameAt(steam, 0)->id == "steam:hades" &&
               gameAt(steam, 1)->id == "steam:solo" && gameAt(steam, 2)->id == "steam:celeste",
           "a store holds its whole library, installed or not, in catalog order");
    expect(gameAt(steam, 0)->ownedIn.empty(), "a launcher's tile carries no store icons");
    expect(!gameAt(steam, 2)->installed,
           "the store's own copy is shown even where another store has it installed");

    const std::vector<ShelfItem> gog =
        opensu::library::launcherShelf(library(), Launcher{Source::Gog});
    expect(gog.size() == 2 && gameAt(gog, 0)->id == "gog:hades", "GOG holds its own Hades");
    expect(opensu::library::launcherShelf({}, Launcher{Source::Epic}).empty(),
           "no games, empty shelf");
}

void testEveryGame() {
    const std::vector<ShelfItem> every = opensu::library::everyGameShelf(library());
    std::vector<ShelfItem> all;
    std::ranges::copy_if(every, std::back_inserter(all), [](const ShelfItem& item) {
        return std::get<Game>(item).source != Source::Rom;
    });
    expect(every.size() == 7 && all.size() == 4, "four titles across the stores, and three ROMs");
    expect(gameAt(all, 0)->id == "steam:hades" &&
               gameAt(all, 0)->ownedIn == stores({Source::Steam, Source::Gog, Source::Epic}),
           "a title in every store is one entry from the preferred store");
    expect(gameAt(all, 1)->id == "epic:celeste" && gameAt(all, 1)->installed &&
               gameAt(all, 1)->ownedIn == stores({Source::Steam, Source::Epic}),
           "an installed copy wins over a preferred store");
    expect(gameAt(all, 2)->id == "steam:solo" && gameAt(all, 2)->ownedIn == stores({Source::Steam}),
           "a title in one store lists that store");
    expect(gameAt(all, 3)->id == "gog:tunic", "uninstalled titles are there too");
}

void testBrowser() {
    ShelfBrowser browser;
    expect(browser.section() == Section::Home, "the browser starts on Home");
    expect(!browser.back().has_value(), "back at a section's top goes nowhere");
    expect(browser.shelf(library(), allReady(), oneAdd(), {}, PlayerFolders{}).size() == 5,
           "Home's shelf");

    expect(cycleFrom(browser, 1, 2) == 0 && browser.section() == Section::Library,
           "R1 reaches Library, first visit at its first slot");
    expect(browser.shelf(library(), allReady(), oneAdd(), {}, PlayerFolders{}).size() == 8,
           "Library's shelf");
    browser.open(Console{"ps2", "PlayStation 2", 2}, 5);
    expect(keyOf(browser.folder()) == "ps2", "the console is open");
    expect(browser.shelf(library(), allReady(), oneAdd(), {}, PlayerFolders{}).size() == 2,
           "its shelf is its ROMs");
    expect(browser.back() == 5, "back restores Library's focus on the console");
    expect(!browser.folder() && browser.section() == Section::Library &&
               browser.shelf(library(), allReady(), oneAdd(), {}, PlayerFolders{}).size() == 8,
           "Library again, not Home");

    browser.open(Console{"ps2", "PlayStation 2", 2}, 5);
    std::vector<Game> gone = library();
    std::erase_if(gone, [](const Game& entry) {
        return entry.sourceId == "ps2";
    });
    expect(browser.shelf(gone, allReady(), oneAdd(), {}, PlayerFolders{}).size() == 7 &&
               !browser.folder(),
           "a console whose ROMs are gone returns to Library");

    browser.open(Launcher{Source::Epic, 2, true}, 1);
    expect(browser.launcher() == Source::Epic && keyOf(browser.folder()) == "launcher:epic",
           "a launcher is open");
    expect(browser.shelf(library(), allReady(), oneAdd(), {}, PlayerFolders{}).size() == 2,
           "its shelf is its store's games");
    expect(browser.back() == 1, "back restores the launcher's slot");
}

void testCycling() {
    ShelfBrowser browser;
    expect(cycleFrom(browser, 1, 2) == 0 && browser.section() == Section::Library,
           "Home to Library");
    expect(cycleFrom(browser, 1, 4) == 2 && browser.section() == Section::Home,
           "Library wraps to Home, which is where it was left");
    expect(cycleFrom(browser, -1, 2) == 4 && browser.section() == Section::Library,
           "L1 from Home wraps to Library, which is where it was left");

    browser.open(Console{"gc", "GameCube", 1}, 4);
    expect(cycleFrom(browser, 1, 0) == 2 && !browser.folder() && browser.section() == Section::Home,
           "leaving Library closes the folder");
    expect(cycleFrom(browser, 1, 2) == 4,
           "Library is remembered at the slot the folder was entered from, not the folder's");
}

void testFolders() {
    expect(!opensu::library::folderOf(ShelfItem{game(Source::Steam, "steam:1")}),
           "a game opens nothing");
    const std::optional<opensu::library::Folder> console =
        opensu::library::folderOf(ShelfItem{Console{"gc", "GameCube", 1}});
    expect(console && opensu::library::name(*console) == "GameCube", "a console's name");
    expect(opensu::library::name(Launcher{Source::Gog, 0, false}) == "GOG",
           "a launcher is its store");
}

void testPlayerFolders() {
    using opensu::library::FolderTile;
    using opensu::library::gameSlot;
    const std::vector<Game> games = library();
    PlayerFolders folders;
    const std::string coop = folders.create("Co-op").value();
    const std::string couch = folders.create("Couch", coop).value();
    const GameSlot hades = gameSlot(games, games.front());
    folders.add(coop, hades);
    folders.add(couch, hades);
    folders.add(coop, gameSlot(games, games.at(4)));
    folders.add(coop, {.key = "title:not in the library"});

    const std::vector<ShelfItem> top = libraryShelf(games, allReady(), oneAdd(), folders);
    const auto* first = std::get_if<FolderTile>(&top.front());
    const auto* second = std::get_if<FolderTile>(&top.at(1));
    expect(first != nullptr && first->id == opensu::library::favouritesId && first->tab &&
               first->builtIn,
           "Library starts with Favourites, a built-in folder shown as a tab");
    expect(second != nullptr && second->id == coop && second->games == 2 && second->folders == 1 &&
               !second->tab,
           "then the player's top folders, counting the games here and the folders inside");
    expect(std::ranges::count_if(top,
                                 [](const ShelfItem& item) {
                                     return std::holds_alternative<FolderTile>(item);
                                 }) == 2,
           "a folder inside another is not at the top");

    const std::vector<ShelfItem> inside = playerFolderShelf(games, folders, coop);
    expect(inside.size() == 3 && std::get_if<FolderTile>(&inside.front()) != nullptr,
           "a folder holds its folders first, then its games");
    expect(gameAt(inside, 1)->title == "Hades" && gameAt(inside, 2)->title == "Only Steam",
           "each game once, as its title, in the library's order");

    ShelfBrowser browser;
    static_cast<void>(cycleFrom(browser, 1, 0));
    browser.open(FolderTile{.id = coop}, 0);
    expect(browser.shelf(games, allReady(), oneAdd(), {}, folders).size() == 3,
           "the open folder's shelf");
    expect(browser.folder() && opensu::library::name(*browser.folder()) == "Co-op",
           "the open folder takes its name from the folders");
    browser.open(FolderTile{.id = couch}, 0);
    expect(browser.shelf(games, allReady(), oneAdd(), {}, folders).size() == 1 &&
               browser.path().size() == 2,
           "a folder opens inside another");
    folders.take(couch, hades);
    expect(browser.shelf(games, allReady(), oneAdd(), {}, folders).empty() &&
               browser.path().size() == 2,
           "a folder that empties stays open");
    expect(browser.back() == 0 && browser.path().size() == 1, "back closes one folder");
    browser.open(FolderTile{.id = couch}, 0);
    expect(browser.backTo(1) == 0 && browser.path().size() == 1,
           "a crumb closes the folders after it");
    browser.open(FolderTile{.id = couch}, 0);
    folders.remove(coop);
    expect(!browser.shelf(games, allReady(), oneAdd(), {}, folders).empty() &&
               browser.path().empty() && browser.takeReturn() == 0,
           "a deleted folder closes, with the folders opened inside it");

    ShelfBrowser tabs;
    folders.add(couch, hades);
    folders.pin(couch);
    static_cast<void>(tabs.shelf(games, allReady(), oneAdd(), {}, folders));
    expect(tabs.tabs().size() == 4, "the dock holds Home, Library, Favourites and Couch");
    static_cast<void>(cycleFrom(tabs, 3, 0));
    expect(tabs.section() == Section::Folder && tabs.tab().folder == couch &&
               tabs.shelf(games, allReady(), oneAdd(), {}, folders).size() == 1,
           "a folder's tab shows its shelf");
    expect(cycleFrom(tabs, 1, 0) == 0 && tabs.section() == Section::Home, "R1 wraps to Home");
    static_cast<void>(cycleFrom(tabs, -1, 0));
    folders.unpin(couch);
    expect(!tabs.shelf(games, allReady(), oneAdd(), {}, folders).empty() &&
               tabs.section() == Section::Library && tabs.takeReturn().has_value(),
           "a tab that goes while it shows leaves Library showing");

    HomeChoices home;
    const std::string inner = folders.create("Inner", couch).value();
    const ShelfItem tile = FolderTile{.id = inner, .name = "Inner"};
    expect(opensu::library::onHome(games, tile, home) == false,
           "a folder is not on Home until the player puts it there");
    opensu::library::setOnHome(games, tile, true, home);
    const std::vector<ShelfItem> onHome = homeShelf(games, allReady(), oneAdd(), home, folders);
    const auto* shown = std::get_if<FolderTile>(&onHome.front());
    expect(shown != nullptr && shown->id == inner, "then it is, at any depth");
}

class FakeProvider final : public opensu::library::Provider {
  public:
    enum class Mode : std::uint8_t { Lists, Absent, Fails };
    FakeProvider(Source source, Mode mode) : source_{source}, mode_{mode} {
    }
    [[nodiscard]] Source source() const override {
        return source_;
    }
    [[nodiscard]] std::vector<Game> list(const std::stop_token& /*stop*/) override {
        if (mode_ == Mode::Absent) {
            throw opensu::library::SourceAbsent{"not installed"};
        }
        if (mode_ == Mode::Fails) {
            throw std::runtime_error{"not logged in"};
        }
        return {game(source_, "steam:9", "9")};
    }

  private:
    Source source_;
    Mode mode_;
};

void testFlatPages() {
    using opensu::library::FlatPages;
    const std::vector<Game> games = library();
    PlayerFolders folders;
    const std::string coop = folders.create("Co-op").value();
    const std::string couch = folders.create("Couch", coop).value();
    folders.add(coop, opensu::library::gameSlot(games, games.front()));
    folders.add(couch, opensu::library::gameSlot(games, games.front()));
    folders.add(couch, opensu::library::gameSlot(games, games.at(4)));
    const auto foldersOn = [](const std::vector<ShelfItem>& shelf) {
        return std::ranges::count_if(shelf, [](const ShelfItem& item) {
            return opensu::library::folderOf(item).has_value();
        });
    };
    const auto gamesOn = [](const std::vector<ShelfItem>& shelf) {
        return static_cast<std::size_t>(std::ranges::count_if(shelf, [](const ShelfItem& item) {
            return std::holds_alternative<Game>(item);
        }));
    };

    ShelfBrowser browser;
    (void)browser.cycle(1);
    FlatPages flat;
    flat.toggle("library");
    const std::vector<ShelfItem> all =
        browser.shelf(games, allReady(), oneAdd(), {}, folders, flat);
    expect(browser.page() == "library" && browser.hasFolders() && foldersOn(all) == 0 &&
               gamesOn(all) == everyGameShelf(games).size(),
           "Library flat is every game once, with no folder");
    expect(std::holds_alternative<opensu::library::AddTile>(all.back()),
           "the tiles that are no folder follow the games");

    browser.open(opensu::library::FolderTile{.id = coop}, 0);
    expect(foldersOn(browser.shelf(games, allReady(), oneAdd(), {}, folders, flat)) == 1,
           "a folder inside a flat page keeps its own folders");
    flat.toggle("folder:" + coop);
    expect(gamesOn(browser.shelf(games, allReady(), oneAdd(), {}, folders, flat)) == 2 &&
               browser.page() == "folder:" + coop,
           "flat, a folder lists its subfolders' games with its own, each once");
    flat.toggle("folder:" + coop);
    expect(foldersOn(browser.shelf(games, allReady(), oneAdd(), {}, folders, flat)) == 1,
           "and the folders come back");
}

void testLoadingLauncher() {
    const std::vector<SourceStatus> sources{{Source::Steam, Availability::Ready, {}},
                                            {Source::Epic, Availability::Loading, {}}};
    const std::vector<ShelfItem> shelf =
        opensu::library::libraryShelf({}, sources, oneAdd(), PlayerFolders{});
    const Launcher* epic = launcherAt(shelf, 2);
    expect(epic != nullptr && epic->loading && !epic->ready,
           "a store whose listing is not in is loading, and is not asking to sign in");
    expect(!launcherAt(shelf, 1)->loading, "a store that listed is not loading");
}

void testCatalogStatuses() {
    Catalog catalog;
    catalog.add(std::make_unique<FakeProvider>(Source::Steam, FakeProvider::Mode::Lists));
    catalog.add(std::make_unique<FakeProvider>(Source::Epic, FakeProvider::Mode::Fails));
    catalog.add(std::make_unique<FakeProvider>(Source::Gog, FakeProvider::Mode::Absent));
    opensu::library::CatalogLoader loader{std::move(catalog)};
    loader.refresh();
    loader.waitIdle();
    const std::optional<opensu::library::CatalogSnapshot> taken = loader.take();
    if (!taken) {
        expect(false, "the listings arrive");
        return;
    }
    const opensu::library::CatalogSnapshot& snapshot = *taken;
    expect(snapshot.games.size() == 1, "the working store still contributes");
    expect(snapshot.sources.size() == 3, "every store reports");
    expect(snapshot.sources[0].availability == Availability::Ready, "a store that lists is ready");
    expect(snapshot.sources[1].availability == Availability::Attention &&
               snapshot.sources[1].detail == "not logged in",
           "a store that fails needs attention, with the reason");
    expect(snapshot.sources[2].availability == Availability::Absent,
           "a store not installed is absent, not a fault");
}

} // namespace

void testRemoteHosts() {
    const auto remote = [](std::string host, std::string name, const std::string& id) {
        Game out = game(Source::Remote, "lan:" + host + ":" + id, id, id);
        out.hostId = std::move(host);
        out.hostName = std::move(name);
        return out;
    };
    const std::vector<Game> games{game(Source::Own, "own:1", "1", "Celeste", true),
                                  remote("bb", "Living room", "a"), remote("aa", "Desk", "b"),
                                  remote("bb", "Living room", "c")};
    const std::vector<ShelfItem> shelf = opensu::library::libraryShelf(
        games, {{Source::Own, Availability::Ready, {}}, {Source::Remote, Availability::Ready, {}}},
        oneAdd(), PlayerFolders{});
    const Launcher* desk = launcherAt(shelf, 2);
    const Launcher* room = launcherAt(shelf, 3);
    expect(launcherAt(shelf, 1)->source == Source::Own && desk != nullptr && room != nullptr &&
               desk->hostName == "Desk" && desk->games == 1 && room->hostName == "Living room" &&
               room->games == 2,
           "each " OPENSU_DISPLAY_NAME
           " on the LAN is a launcher after the player's own, by its name");
    expect(keyOf(opensu::library::folderOf(shelf.at(3))) == "launcher:lan:bb",
           "named by its peer id");
    const std::vector<ShelfItem> held = opensu::library::launcherShelf(games, *room);
    expect(held.size() == 2 && gameAt(held, 0)->id == "lan:bb:a" &&
               gameAt(held, 1)->id == "lan:bb:c",
           "it holds that " OPENSU_DISPLAY_NAME "'s games only");
    expect(opensu::library::homeShelf(games, {}, {}, {}, PlayerFolders{}).size() == 1,
           "Home leaves them to their launchers");

    std::vector<Game> away = games;
    away[2].hostOnline = false;
    const std::vector<ShelfItem> offline = opensu::library::libraryShelf(
        away, {{Source::Own, Availability::Ready, {}}, {Source::Remote, Availability::Ready, {}}},
        oneAdd(), PlayerFolders{});
    const Launcher* gone = launcherAt(offline, 2);
    expect(gone != nullptr && gone->hostName == "Desk" && !gone->online && gone->games == 1 &&
               opensu::library::launcherShelf(away, *gone).size() == 1,
           "an offline " OPENSU_DISPLAY_NAME " keeps its launcher, which still lists its games");

    // Fedora's library inside its launcher, laid out as this one's.
    const auto on = [&remote](const std::string& id, std::string source, std::string platform) {
        Game out = remote("ff", "Fedora", id);
        out.remote.source = std::move(source);
        out.remote.platform = std::move(platform);
        return out;
    };
    std::vector<Game> fedora{on("steam:1", "steam", "Steam"), on("own:2", "own", "Linux"),
                             on("rom:3", "emulator", "PlayStation 2"),
                             on("steam:4", "steam", "Steam"),
                             on("own:5", "own", "Windows \xC2\xB7 Wine")};
    Game twoWays = on("rom:6", "emulator", "PlayStation 2");
    twoWays.id += "#PCSX2";
    fedora.push_back(twoWays);
    twoWays.id = "lan:ff:rom:6#AetherSX2";
    fedora.push_back(twoWays);
    const Launcher host{.source = Source::Remote, .hostId = "ff", .hostName = "Fedora"};
    const std::vector<ShelfItem> inside = opensu::library::launcherShelf(fedora, host);
    const Launcher* steam = launcherAt(inside, 0);
    const Launcher* native = launcherAt(inside, 1);
    const Launcher* wine = launcherAt(inside, 2);
    const Console* ps2 = inside.size() > 3 ? std::get_if<Console>(&inside.at(3)) : nullptr;
    expect(inside.size() == 4 && steam != nullptr && steam->source == Source::Steam &&
               steam->games == 2 && native != nullptr && native->source == Source::Own &&
               !native->wine && wine != nullptr && wine->wine && ps2 != nullptr &&
               ps2->system == "ps2" && ps2->games == 2,
           "another " OPENSU_DISPLAY_NAME
           "'s launcher opens on its stores, own games and consoles, "
           "each game counted once");
    expect(opensu::library::name(opensu::library::Folder{*steam}) == "Steam" &&
               opensu::library::name(opensu::library::Folder{*native}) == "Linux" &&
               keyOf(opensu::library::Folder{*steam}) == "launcher:steam:ff" &&
               keyOf(opensu::library::Folder{*ps2}) == "ps2:ff",
           "named as its source there, kept apart from this one's");
    expect(opensu::library::launcherShelf(fedora, *steam).size() == 2 &&
               opensu::library::consoleShelf(fedora, *ps2).size() == 3 &&
               opensu::library::withinHost(inside.at(0)) && !opensu::library::withinHost(host),
           "each holds that " OPENSU_DISPLAY_NAME "'s games of it");
    const std::vector<ShelfItem> every = opensu::library::everyGameShelf(away);
    expect(std::ranges::none_of(every,
                                [](const ShelfItem& item) {
                                    const Game* found = std::get_if<Game>(&item);
                                    return found != nullptr && found->hostId == "aa";
                                }),
           "nowhere else lists its games");
}

void testTagFolders() {
    using opensu::library::FolderTile;
    using opensu::library::gameSlot;
    using opensu::library::tagCounts;
    using opensu::library::tagRule;
    std::vector<Game> games = library();
    games.at(0).tags = {3841, 492};
    games.at(4).tags = {492};
    games.at(7).tags = {999};
    const std::map<std::uint32_t, std::string> names{{3841, "Local Co-Op"}, {492, "Indie"}};
    const std::vector<opensu::library::TagCount> counted = tagCounts(games, names);
    expect(counted.size() == 2 && counted.at(0).name == "Indie" && counted.at(0).games == 2 &&
               counted.at(1).name == "Local Co-Op" && counted.at(1).games == 1,
           "the tags with names, each game counted once, the most carried first");
    const GameSlot gogHades = gameSlot(games, games.at(8));
    expect(std::ranges::find(gogHades.rules, tagRule(3841)) != gogHades.rules.end(),
           "a copy meets the rules of the tags its Steam copy carries");
    PlayerFolders folders;
    const std::string indie = folders.create("Indie", {}, tagRule(492)).value();
    const std::vector<ShelfItem> top = libraryShelf(games, allReady(), oneAdd(), folders);
    const auto* tile = std::get_if<FolderTile>(&top.at(1));
    expect(tile != nullptr && tile->id == indie && tile->games == 2,
           "an automatic folder counts the games carrying its tag");
}

void testInstalledFolder() {
    using opensu::library::gameSlot;
    using opensu::library::installedRule;
    const auto holds = [](const std::vector<Game>& games, const Game& game) {
        const std::vector<std::string> rules = gameSlot(games, game).rules;
        return std::ranges::find(rules, installedRule) != rules.end();
    };
    Game here;
    here.id = "steam:1";
    here.source = Source::Steam;
    here.sourceId = "1";
    here.title = "Here";
    here.installed = true;
    Game streamed;
    streamed.id = "lan:pc:steam:2";
    streamed.source = Source::Remote;
    streamed.hostId = "pc";
    streamed.title = "There";
    streamed.installed = true;
    Game owned = here;
    owned.id = "steam:3";
    owned.sourceId = "3";
    owned.title = "Owned";
    owned.installed = false;
    std::vector<Game> games{here, streamed, owned};
    expect(holds(games, games[0]) && !holds(games, games[1]) && !holds(games, games[2]),
           "the installed games' folder holds neither a streamed game nor one only owned");
    games[1].title = "Here";
    expect(holds(games, games[1]), "and holds a game that is here and on another device");
}

int main() try {
    try {
        testHomeShelf();
        testInstalledFolder();
        testHomeChoices();
        testLibraryOnHome();
        testVersionsOnHome();
        testPairedHomes();
        testEmptyHome();
        testLibraryShelf();
        testLibraryLaunchers();
        testFriends();
        testOwnKinds();
        testConsoleShelf();
        testLauncherShelf();
        testRemoteHosts();
        testPlayingOnHost();
        testEveryGame();
        testBrowser();
        testCycling();
        testFolders();
        testPlayerFolders();
        testFlatPages();
        testTagFolders();
        testLoadingLauncher();
        testCatalogStatuses();
        std::printf("shelf: all checks passed\n");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: unhandled exception: %s\n", error.what());
        return 1;
    }
} catch (...) {
    return opensu::test::escaped();
}
