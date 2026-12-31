// The library view: text folding, search ranking, each filter, each sort, hidden games and the
// play history that feeds the recent sort.
#include "library/library_query.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <variant>
#include <vector>

#include "library/play_history.hpp"
#include "library/shelf_order.hpp"
#include "library/text_fold.hpp"
#include "library/titles.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu::library;
using opensu::test::expect;

Game game(Source source, std::string id, std::string title, bool installed = true,
          std::string sourceId = {}) {
    Game out;
    out.source = source;
    out.id = std::move(id);
    out.title = std::move(title);
    out.installed = installed;
    out.sourceId = sourceId.empty() ? out.id : std::move(sourceId);
    return out;
}

std::vector<Game> catalog() {
    return {
        game(Source::Steam, "steam:1", "Hades"),
        game(Source::Epic, "epic:celeste", "Celeste", false),
        game(Source::Gog, "gog:tunic", "Tunic", false),
        game(Source::Steam, "steam:2", "Pok\xC3\xA9mon Legends"),
        game(Source::Epic, "epic:ark", "The Ark of Light"),
        game(Source::Rom, "rom:gc:1", "Super Mario Sunshine", true, "gc"),
        game(Source::Rom, "rom:gc:2", "Mario Kart: Double Dash", true, "gc"),
    };
}

std::vector<SourceStatus> sources() {
    return {SourceStatus{Source::Steam, Availability::Ready, {}},
            SourceStatus{Source::Epic, Availability::Ready, {}},
            SourceStatus{Source::Gog, Availability::Ready, {}}};
}

std::vector<std::string> titles(const std::vector<Game>& games) {
    std::vector<std::string> out;
    out.reserve(games.size());
    for (const Game& g : games) {
        out.push_back(g.title);
    }
    return out;
}

std::vector<std::string> gameTitles(const std::vector<ShelfItem>& items) {
    std::vector<std::string> out;
    for (const ShelfItem& item : items) {
        if (const auto* g = std::get_if<Game>(&item)) {
            out.push_back(g->title);
        }
    }
    return out;
}

bool has(const std::vector<std::string>& list, const std::string& title) {
    for (const std::string& entry : list) {
        if (entry == title) {
            return true;
        }
    }
    return false;
}

void foldingIgnoresCaseAccentsAndMarks() {
    expect(foldText("Pok\xC3\xA9mon") == "pokemon", "accents fold");
    expect(foldText("\xC3\x86on  FLUX\t") == "aeon flux", "ligatures, case and white space fold");
    expect(foldText("Zelda\xE2\x84\xA2: Link\xE2\x80\x99s") == "zelda: link's",
           "the trade mark goes and the curly quote reads as an apostrophe");
    expect(foldText("e\xCC\x81") == "e", "a combining mark is dropped");
    expect(foldText("\xE6\x97\xA5\xE6\x9C\xAC") == "\xE6\x97\xA5\xE6\x9C\xAC",
           "other scripts stay");
}

void searchRanksPrefixThenWordThenInside() {
    LibraryView view{catalog(), sources()};
    expect(gameTitles(searchShelf(view, PlayerFolders{}, "ark")) ==
               std::vector<std::string>{"The Ark of Light"},
           "a word inside a title is found");
    const auto mario = gameTitles(searchShelf(view, PlayerFolders{}, "MARIO"));
    expect(mario.size() == 2 && mario[0] == "Mario Kart: Double Dash",
           "a title that begins with the text outranks one with it as a later word");
    const auto inside = gameTitles(searchShelf(view, PlayerFolders{}, "ar"));
    expect(inside.size() == 3 && inside[0] == "The Ark of Light",
           "a word start comes before a match inside a word");
    expect(has(gameTitles(searchShelf(view, PlayerFolders{}, "pokemon")), "Pok\xC3\xA9mon Legends"),
           "the plain spelling finds the accented title");
    expect(
        has(gameTitles(searchShelf(view, PlayerFolders{}, "  LEGENDS ")), "Pok\xC3\xA9mon Legends"),
        "case and spaces do not matter");
    expect(searchShelf(view, PlayerFolders{}, "").empty(), "no text finds nothing");
    std::vector<Game> copied = catalog();
    Game here;
    here.source = Source::Rom;
    here.id = "rom:/roms/PS2/Ben 10 - Protector of Earth (USA).chd";
    here.sourceId = "ps2";
    here.title = "Ben 10 - Protector of Earth";
    here.installed = true;
    Game there = here;
    there.source = Source::Remote;
    there.id = "lan:desk:" + here.id;
    there.hostId = "desk";
    there.remote.source = "rom";
    copied.push_back(here);
    copied.push_back(there);
    expect(
        gameTitles(searchShelf(LibraryView{copied, sources()}, PlayerFolders{}, "ben 10")).size() ==
            1,
        "a ROM also on another " OPENSU_DISPLAY_NAME " is found once");
    expect(searchShelf(view, PlayerFolders{}, "zzzz").empty(), "an unmatched text finds nothing");
}

void searchFindsWordsApart() {
    using opensu::library::matchRank;
    expect(matchRank("zelda3d: revamped", "zelda revamped") == 3, "words with others between");
    expect(matchRank("zelda3d: revamped", "revamped zelda") == 3, "in any order");
    expect(matchRank("the zelda revamped", "zelda revamped") == 1, "an exact phrase ranks first");
    expect(!matchRank("zelda3d: revamped", "zelda mario"), "each of them has to be there");
}

void searchFindsAProgramAfterTitles() {
    std::vector<Game> games = catalog();
    Game freeze;
    freeze.source = Source::Own;
    freeze.id = "own:30";
    freeze.sourceId = "30";
    freeze.title = "Donkey Kong Country: Tropical Freeze";
    freeze.file = "/g/Country-Box-linux-x86_64.AppImage";
    freeze.appImage = true;
    freeze.installed = true;
    Game rom;
    rom.source = Source::Rom;
    rom.id = "rom:/r/freeze.nsp";
    rom.sourceId = "switch";
    rom.title = freeze.title;
    rom.installed = true;
    rom.lastPlayed = std::chrono::system_clock::now();
    Game titled;
    titled.source = Source::Steam;
    titled.id = "steam:9";
    titled.sourceId = "9";
    titled.title = "My Country-Box";
    games.insert(games.end(), {freeze, rom, titled});
    const LibraryView view{games, sources()};
    expect(gameTitles(searchShelf(view, PlayerFolders{}, "country-box")) ==
               std::vector<std::string>{"My Country-Box", "Donkey Kong Country: Tropical Freeze"},
           "a game is found by the program that runs one of its versions, after the titles");
}

void searchFindsAPortUnderItsGame() {
    Game rom;
    rom.source = Source::Rom;
    rom.id = "rom:/r/oot3d.3ds";
    rom.sourceId = "3ds";
    rom.title = "The Legend of Zelda: Ocarina of Time 3D";
    rom.installed = true;
    Game port;
    port.source = Source::Own;
    port.id = "own:4";
    port.sourceId = "4";
    port.title = rom.title;
    port.versionOf = rom.title;
    port.portName = "Revamped";
    port.installed = true;
    const std::vector<Game> games{rom, port};
    expect(searchShelf(LibraryView{games, sources()}, PlayerFolders{}, "zelda revamped").size() ==
               1,
           "a port is found by its label under the game it plays");
}

void searchFindsFoldersBeforeGames() {
    LibraryView view{catalog(), sources()};
    const auto items = searchShelf(view, PlayerFolders{}, "steam");
    expect(!items.empty() && !std::holds_alternative<Game>(items.front()),
           "the Steam folder is found by name");
}

void filtersNarrowTheView() {
    const HiddenGames none;
    ViewOptions options;
    options.filter.where = Where::Here;
    const LibraryView installed =
        applyOptions(catalog(), sources(), options, none, PlayerFolders{});
    expect(installed.games.size() == 5, "uninstalled games drop out");
    expect(!has(titles(installed.games), "Tunic"), "Tunic is not installed");

    options = ViewOptions{};
    options.filter.source = "launcher:epic";
    const LibraryView epic = applyOptions(catalog(), sources(), options, none, PlayerFolders{});
    expect(titles(epic.games).size() == 2, "only Epic's games remain");
    for (const SourceStatus& status : epic.sources) {
        expect((status.source == Source::Epic) == (status.availability != Availability::Absent),
               "the other stores' launchers are left out");
    }

    options.filter.source = "gc";
    const LibraryView gc = applyOptions(catalog(), sources(), options, none, PlayerFolders{});
    expect(gc.games.size() == 2 && gc.games[0].source == Source::Rom, "a system filters its ROMs");

    options = ViewOptions{};
    options.filter.source = "launcher:steam";
    options.filter.where = Where::Here;
    const LibraryView both = applyOptions(catalog(), sources(), options, none, PlayerFolders{});
    expect(both.games.size() == 2, "filters combine");
    expect(narrowing(options) && !narrowing(ViewOptions{}), "narrowing sees a filter");
    ViewOptions sortOnly;
    sortOnly.sort = SortKey::Name;
    expect(!narrowing(sortOnly), "a sort alone does not narrow");
}

void sortsOrderTheView() {
    const HiddenGames none;
    ViewOptions options;
    options.sort = SortKey::Name;
    const auto byName =
        titles(applyOptions(catalog(), sources(), options, none, PlayerFolders{}).games);
    expect(byName[0] == "Celeste", "name order starts alphabetically");
    expect(byName.back() == "Tunic", "and ends with Tunic");
    expect(byName[3] == "Pok\xC3\xA9mon Legends", "an accented title sorts as its plain spelling");

    options.sort = SortKey::Store;
    const LibraryView byStore = applyOptions(catalog(), sources(), options, none, PlayerFolders{});
    expect(byStore.games.front().source == Source::Steam, "Steam first");
    expect(byStore.games.back().source == Source::Rom, "ROMs last");

    std::vector<Game> played = catalog();
    played[4].lastPlayed = std::chrono::system_clock::now();
    options.sort = SortKey::Recent;
    expect(applyOptions(played, sources(), options, none, PlayerFolders{}).games.front().title ==
               "The Ark of Light",
           "recently played comes first");
    for (const SortKey sort : allSortKeys) {
        expect(sortKeyOf(key(sort)) == sort, "a sort round-trips through its key");
    }
    expect(!sortKeyOf("bogus"), "an unknown key is nothing");
}

void playingAnyVersionLeadsTheRecentGames() {
    const auto now = std::chrono::system_clock::now();
    std::vector<Game> games{
        game(Source::Steam, "steam:1", "Hades"),
        game(Source::Rom, "rom:psx:1", "Toy Story 2", true, "psx"),
        game(Source::Own, "own:port", "Toy Story 2 Revamped"),
    };
    games[0].lastPlayed = now - std::chrono::hours{1};
    games[2].lastPlayed = now;
    games[2].versionOf = "Toy Story 2";
    games[2].portTitled = true;
    ViewOptions options;
    options.sort = SortKey::Recent;
    const HiddenGames none;
    const LibraryView view = applyOptions(games, sources(), options, none, PlayerFolders{});
    std::vector<ShelfItem> shelf = everyGameShelf(view.games);
    showCopies(shelf, TitleCopies{view.games}, false);
    const Game& first = std::get<Game>(shelf.front());
    expect(shelf.size() == 2 && first.id == "rom:psx:1",
           "a game whose port was just played leads the recently played ones");
    expect(first.lastPlayed == now, "and its tile says when");
}

void hiddenGamesLeaveEverywhereButTheHiddenFilter() {
    HiddenGames hidden;
    const std::vector<Game> games = catalog();
    hidden.set(games[0], true);
    hidden.set(games[5], true);
    expect(hidden.contains(games[0]) && hidden.contains(games[5]), "hidden games are known");
    Game epicCopy = game(Source::Epic, "epic:hades", "HADES");
    expect(hidden.contains(epicCopy), "a store title is hidden in every store");
    expect(!hidden.contains(games[6]), "another ROM is not hidden");

    ViewOptions options;
    const LibraryView shown = applyOptions(games, sources(), options, hidden, PlayerFolders{});
    expect(!has(titles(shown.games), "Hades") && !has(titles(shown.games), "Super Mario Sunshine"),
           "hidden games leave the view");
    expect(gameTitles(searchShelf(shown, PlayerFolders{}, "hades")).empty(), "and search");
    expect(shown.games.size() == 5, "the rest stay");

    options.filter.hidden = true;
    const LibraryView only = applyOptions(games, sources(), options, hidden, PlayerFolders{});
    expect(only.games.size() == 2, "the hidden filter shows only the hidden games");
    expect(!gameTitles(searchShelf(only, PlayerFolders{}, "hades")).empty(),
           "and search finds them there");

    hidden.set(games[0], false);
    expect(!hidden.contains(games[0]) && hidden.keys().size() == 1, "unhide removes the key");
    hidden.set(games[0], false);
    expect(hidden.keys().size() == 1, "unhiding twice changes nothing");
    expect(HiddenGames{{"id:b", "id:a", "id:a"}}.keys() ==
               std::vector<std::string>({"id:a", "id:b"}),
           "keys are sorted and unique");
}

void theStoreFilterListsWhatIsPresent() {
    const std::vector<SourceChoice> choices = filterChoices(catalog(), sources(), {}).sources;
    bool epic = false;
    bool gc = false;
    for (const SourceChoice& choice : choices) {
        epic = epic || choice.key == "launcher:epic";
        gc = gc || choice.key == "gc";
    }
    expect(epic && gc, "a store and a system with ROMs are choices");
}

void resultsDescribeTheirOwner() {
    Game owned = game(Source::Steam, "steam:9", "Hades");
    owned.ownedIn = {Source::Steam, Source::Gog};
    expect(describeResult(owned).find("Steam") == 0 &&
               describeResult(owned).find("GOG") != std::string::npos,
           "a game lists its stores");
    expect(describeResult(game(Source::Rom, "r", "x", true, "gc")) != "gc",
           "a ROM names its system");
    expect(describeResult(Launcher{Source::Epic, 0, true, false}) == "Store",
           "a launcher is a store");
}

void visibleShelfSearchesOrBrowses() {
    ShelfBrowser browser;
    ViewOptions options;
    const HiddenGames none;
    const auto browse =
        visibleShelf(browser, catalog(), sources(), {}, options, none, {}, PlayerFolders{}, {});
    options.search = "tunic";
    const auto search =
        visibleShelf(browser, catalog(), sources(), {}, options, none, {}, PlayerFolders{}, {});
    expect(gameTitles(search) == std::vector<std::string>{"Tunic"}, "a search lists its results");
    expect(browse.size() != search.size(), "and the browser's shelf otherwise");
}

/// Twin on Steam, installed, and on Epic, not installed.
std::vector<Game> twins() {
    return {game(Source::Steam, "steam:twin", "Twin"),
            game(Source::Epic, "epic:twin", "Twin", false)};
}

std::string gameIdAt(const std::vector<ShelfItem>& shelf, std::size_t index) {
    return std::get<Game>(shelf.at(index)).id;
}

void shelvesShowTheTopCopy() {
    std::vector<Game> games = twins();
    const HiddenGames none;
    const HomeChoices home;
    const ViewOptions options;
    ShelfBrowser browser;
    browser.open(Launcher{Source::Epic, 1, true, false}, 0);
    expect(gameIdAt(visibleShelf(browser, games, sources(), {}, options, none, home,
                                 PlayerFolders{}, {}),
                    0) == "steam:twin",
           "a never played title shows its top copy on Epic's page too");
    expect(!keepsOwnCopy(browser, options), "a store's page keeps no copy of its own");

    games[1].installed = true;
    games[1].lastPlayed = std::chrono::system_clock::now();
    ShelfBrowser onHomeBrowser;
    const auto onHome =
        visibleShelf(onHomeBrowser, games, sources(), {}, options, none, home, PlayerFolders{}, {});
    expect(onHome.size() == 1 && gameIdAt(onHome, 0) == "epic:twin",
           "Home keeps the title and shows the copy last played");
    expect(std::get<Game>(onHome.at(0)).ownedIn == std::vector{Source::Steam, Source::Epic},
           "with every store's icon");

    ShelfBrowser steamPage;
    steamPage.open(Launcher{Source::Steam, 1, true, false}, 0);
    const auto steam =
        visibleShelf(steamPage, games, sources(), {}, options, none, home, PlayerFolders{}, {});
    expect(steam.size() == 1 && gameIdAt(steam, 0) == "epic:twin" &&
               std::get<Game>(steam.at(0)).ownedIn.empty(),
           "the title still lists on Steam's page, as the copy last played, without icons");

    games[0].updateAvailable = true;
    const auto badged =
        visibleShelf(steamPage, games, sources(), {}, options, none, home, PlayerFolders{}, {});
    expect(std::get<Game>(badged.at(0)).updateOnCopy &&
               !std::get<Game>(badged.at(0)).updateAvailable,
           "the tile carries an update of a copy under it, and the top copy has none of its own");
}

void pagesOfTheirOwnCopyKeepIt() {
    std::vector<Game> games = twins();
    Game own = games.front();
    own.id = "own:twin";
    own.source = Source::Own;
    games.push_back(own);
    games[1].lastPlayed = std::chrono::system_clock::now();
    const HiddenGames none;
    const HomeChoices home;
    const ViewOptions options;
    ShelfBrowser browser;
    browser.open(Launcher{Source::Own, 1, true, false}, 0);
    expect(keepsOwnCopy(browser, options), "the player's own games keep their own copy");
    expect(gameIdAt(visibleShelf(browser, games, sources(), {}, options, none, home,
                                 PlayerFolders{}, {}),
                    0) == "own:twin",
           "and shows it past the copy last played");
    ViewOptions ownOnly;
    ownOnly.filter.source = "launcher:own:windows";
    expect(keepsOwnCopy(ShelfBrowser{}, ownOnly), "so does a filter to it");
}

void filtersLeaveTheTopCopy() {
    std::vector<Game> games = twins();
    games[1].installed = true;
    games[1].lastPlayed = std::chrono::system_clock::now();
    const HiddenGames none;
    const HomeChoices home;
    ShelfBrowser browser;

    ViewOptions steamOnly;
    steamOnly.filter.source = "launcher:steam";
    expect(gameIdAt(visibleShelf(browser, games, sources(), {}, steamOnly, none, home,
                                 PlayerFolders{}, {}),
                    0) == "epic:twin",
           "a source filter leaving the top copy out does not change it");

    games[1].installed = false;
    ViewOptions installed;
    installed.filter.where = Where::Here;
    expect(applyOptions(games, sources(), installed, none, PlayerFolders{}).games.size() == 1,
           "a title with an installed copy can be launched now");
    expect(gameIdAt(visibleShelf(browser, games, sources(), {}, installed, none, home,
                                 PlayerFolders{}, {}),
                    0) == "steam:twin",
           "and shows it, past a copy played and since uninstalled");
}

/// Running games first, then favourites, then the rest, in every list; on Home a running game
/// leads whatever would keep it off.
void runningThenFavouritesLead() {
    std::vector<Game> games = catalog();
    games.at(3).favourite = true;
    const HiddenGames none;
    const HomeChoices home;
    ViewOptions byName;
    byName.sort = SortKey::Name;
    ShelfBrowser library;
    library.open(Launcher{Source::Steam, 2, true, false}, 0);
    const auto all = gameTitles(
        visibleShelf(library, games, sources(), {}, byName, none, home, PlayerFolders{}, {}));
    expect(all == std::vector<std::string>{"Pok\xC3\xA9mon Legends", "Hades"},
           "a favourite comes before the rest");

    ViewOptions plain = byName;
    plain.banded = false;
    plain.installedFirst = false;
    expect(gameTitles(visibleShelf(library, games, sources(), {}, plain, none, home,
                                   PlayerFolders{}, RunningGames{.here = {"steam:1"}})) ==
               std::vector<std::string>{"Hades", "Pok\xC3\xA9mon Legends"},
           "without the bands the sort alone orders them");

    const RunningGames hades{.here = {"steam:1"}};
    expect(gameTitles(visibleShelf(library, games, sources(), {}, byName, none, home,
                                   PlayerFolders{}, hades)) ==
               std::vector<std::string>{"Hades", "Pok\xC3\xA9mon Legends"},
           "a running game comes before the favourites");

    const RunningGames tunic{.here = {"gog:tunic"}};
    ViewOptions search = byName;
    search.search = "u";
    const auto found = gameTitles(
        visibleShelf(library, games, sources(), {}, search, none, home, PlayerFolders{}, tunic));
    expect(!found.empty() && found.front() == "Tunic", "and leads a search's results");

    HiddenGames hidden;
    hidden.set(games.at(2), true);
    ViewOptions installedOnly;
    installedOnly.filter.where = Where::Here;
    ShelfBrowser onHome;
    const auto homeShelf = visibleShelf(onHome, games, sources(), {}, installedOnly, hidden, home,
                                        PlayerFolders{}, tunic);
    expect(!homeShelf.empty() && std::holds_alternative<Game>(homeShelf.front()) &&
               std::get<Game>(homeShelf.front()).id == "gog:tunic",
           "on Home a running game comes first, though hidden and not installed");
    const auto stopped = visibleShelf(onHome, games, sources(), {}, installedOnly, hidden, home,
                                      PlayerFolders{}, {});
    expect(std::ranges::none_of(stopped,
                                [](const ShelfItem& item) {
                                    const auto* g = std::get_if<Game>(&item);
                                    return g != nullptr && g->id == "gog:tunic";
                                }),
           "and leaves once it stops");
}

/// A paired openSU's copy of a game this one also has, running there, leads Home here.
/// Installed games come first in every sort, favourites included, until the player turns it off;
/// a search keeps its ranking.
void installedGamesComeFirst() {
    std::vector<Game> games{
        game(Source::Steam, "steam:1", "Abzu", false), game(Source::Steam, "steam:2", "Braid"),
        game(Source::Steam, "steam:3", "Cuphead", false), game(Source::Steam, "steam:4", "Dredge")};
    games.at(2).favourite = true;
    const HiddenGames none;
    const HomeChoices home;
    ShelfBrowser library;
    library.open(Launcher{Source::Steam, 4, true, false}, 0);
    const auto shown = [&](const ViewOptions& options, const RunningGames& running = {}) {
        return gameTitles(visibleShelf(library, games, sources(), {}, options, none, home,
                                       PlayerFolders{}, running));
    };
    using Titles = std::vector<std::string>;
    ViewOptions options;
    for (const SortKey sort : allSortKeys) {
        options.sort = sort;
        expect(shown(options) == Titles{"Braid", "Dredge", "Cuphead", "Abzu"},
               "installed first, a favourite leading the games not installed");
    }
    options.sort = SortKey::Name;
    expect(shown(options, RunningGames{.here = {"steam:1"}}).front() == "Abzu",
           "a running game still leads");
    options.search = "abzu";
    expect(shown(options) == Titles{"Abzu"}, "a search finds a game not installed");
    options.search.clear();
    options.installedFirst = false;
    for (const SortKey sort : allSortKeys) {
        options.sort = sort;
        expect(shown(options) == Titles{"Cuphead", "Abzu", "Braid", "Dredge"},
               "off, installed or not makes no difference");
    }
}

void aGameRunningOnAPairedOpenSULeadsHome() {
    std::vector<Game> games = catalog();
    Game there = game(Source::Remote, "lan:fedora:rom:gc:1", "Super Mario Sunshine", true, "gc");
    there.hostId = "fedora";
    there.hostName = "fedora";
    there.playingAs = {""};
    games.push_back(there);
    const RunningGames running{.here = {}, .paired = {there.id}};
    ShelfBrowser onHome;
    const auto shelf = visibleShelf(onHome, games, sources(), {}, ViewOptions{}, HiddenGames{},
                                    HomeChoices{}, PlayerFolders{}, running);
    expect(!shelf.empty() && std::holds_alternative<Game>(shelf.front()) &&
               std::get<Game>(shelf.front()).title == "Super Mario Sunshine",
           "the title running on the paired openSU comes first on Home");
}

void playHistoryKeepsTheLaterTime() {
    using namespace std::chrono;
    PlayHistory history;
    const auto now = system_clock::now();
    history.record("epic:celeste", now);
    history.record("steam:1", now - hours{100});
    std::vector<Game> games = catalog();
    games[0].lastPlayed = now - hours{1};
    games[1].installed = true;
    history.apply(games);
    expect(
        duration_cast<seconds>(opensu::test::need(games[1].lastPlayed, "a time") - now).count() ==
            0,
        "a game with no time takes the recorded one");
    expect(opensu::test::need(games[0].lastPlayed, "a time") > now - hours{2},
           "a later store time is kept");
    expect(history.entries().size() == 2, "entries are kept by id");
    expect(PlayHistory{history.entries()} == history, "entries round-trip");
}

} // namespace

int main() try {
    foldingIgnoresCaseAccentsAndMarks();
    searchRanksPrefixThenWordThenInside();
    searchFindsWordsApart();
    searchFindsAProgramAfterTitles();
    searchFindsAPortUnderItsGame();
    searchFindsFoldersBeforeGames();
    filtersNarrowTheView();
    sortsOrderTheView();
    playingAnyVersionLeadsTheRecentGames();
    hiddenGamesLeaveEverywhereButTheHiddenFilter();
    theStoreFilterListsWhatIsPresent();
    resultsDescribeTheirOwner();
    visibleShelfSearchesOrBrowses();
    shelvesShowTheTopCopy();
    pagesOfTheirOwnCopyKeepIt();
    filtersLeaveTheTopCopy();
    runningThenFavouritesLead();
    installedGamesComeFirst();
    aGameRunningOnAPairedOpenSULeadsHome();
    playHistoryKeepsTheLaterTime();
    std::printf("library_query: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
