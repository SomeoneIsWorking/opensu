// The shelf in rows: Home's, a page's by kind, and what the player's choices take out of them.
#include "library/shelf_rows.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu::library;
using opensu::test::expect;

Game game(Source source, std::string id, std::string title, std::string sourceId = {}) {
    Game out;
    out.source = source;
    out.id = std::move(id);
    out.title = std::move(title);
    out.installed = true;
    out.sourceId = sourceId.empty() ? out.id : std::move(sourceId);
    return out;
}

/// `game` played `days` ago.
Game played(Game game, int days) {
    game.lastPlayed = std::chrono::system_clock::now() - std::chrono::hours{24 * days};
    return game;
}

/// What a page is made from; a test changes what it is about.
struct Page {
    std::vector<Game> games{
        played(game(Source::Steam, "steam:1", "Hades"), 3),
        game(Source::Steam, "steam:2", "Celeste"),
        played(game(Source::Rom, "rom:gc:1", "Super Mario Sunshine", "gc"), 1),
        game(Source::Rom, "rom:gc:2", "Mario Kart: Double Dash", "gc"),
    };
    std::vector<SourceStatus> sources{SourceStatus{Source::Steam, Availability::Ready, {}}};
    std::vector<AddTile> adds{{.id = "add:game", .name = "Add a game", .caption = {}}};
    ViewOptions options;
    HomeChoices home;
    PlayerFolders folders;
    RunningGames running;
    ShelfBrowser browser;

    [[nodiscard]] RowedShelf shown() {
        return visibleRows(browser, games, sources, adds, options, {}, home, folders, running);
    }
};

/// Each row as "title: tile, tile".
std::vector<std::string> spelled(const RowedShelf& shelf) {
    std::vector<std::string> out;
    std::size_t at = 0;
    for (const ShelfRow& row : shelf.rows) {
        std::string line = row.title + ":";
        for (std::size_t i = 0; i < row.count; ++i, ++at) {
            const ShelfItem& item = shelf.items.at(at);
            const auto* game = std::get_if<Game>(&item);
            const std::optional<Folder> folder = folderOf(item);
            line += (i == 0 ? " " : ", ") + (game != nullptr ? game->title
                                             : folder        ? "[" + name(*folder) + "]"
                                                             : "+");
        }
        out.push_back(std::move(line));
    }
    expect(at == shelf.items.size(), "the rows account for every tile");
    return out;
}

bool has(const std::vector<std::string>& lines, const std::string& line) {
    return std::ranges::find(lines, line) != lines.end();
}

void homeIsRows() {
    Page page;
    page.folders.add(favouritesId, gameSlot(page.games, page.games[1]));
    const RowedShelf shelf = page.shown();
    const std::vector<std::string> rows = spelled(shelf);
    expect(rows.size() == 4 && rows[0] == "Continue playing: Super Mario Sunshine, Hades",
           "what was played comes first, the latest at its head");
    expect(rows[1] == "Favourites: Celeste", "then the favourites");
    expect(rows[2] == "Steam: Celeste, Hades",
           "then the store, its favourites first, with games that stand above too");
    expect(rows[3].starts_with("GameCube: "), "then the console");
    expect(std::ranges::none_of(shelf.rows, &ShelfRow::wraps), "Home's rows run off the screen");
    const auto& celeste = std::get<Game>(shelf.items.at(2));
    expect(celeste.favourite && !std::get<Game>(shelf.items.at(0)).favourite,
           "a game says whether it is a favourite");
}

void aRunningGameLeads() {
    Page page;
    page.running.here = {"steam:2"};
    expect(spelled(page.shown())[0] == "Continue playing: Celeste, Super Mario Sunshine, Hades",
           "a running game leads what was played, played before or not");
}

void whatIsTakenOffHomeIsInNoRow() {
    Page page;
    const ShelfItem hades{page.games[0]};
    setOnHome(page.games, hades, false, page.home);
    page.home.set(HomeChoices::consoleKey("gc"), consoleOnHomeByDefault, false);
    const std::vector<std::string> rows = spelled(page.shown());
    expect(rows ==
               std::vector<std::string>{"Continue playing: Super Mario Sunshine", "Steam: Celeste"},
           "neither the game nor the console's row");
}

void aLongRowEndsInItsFolder() {
    Page page;
    page.games.clear();
    for (int i = 0; i < 40; ++i) {
        page.games.push_back(
            game(Source::Steam, "steam:" + std::to_string(i + 1), "Game " + std::to_string(i)));
    }
    const RowedShelf shelf = page.shown();
    expect(shelf.rows.size() == 1 && shelf.rows[0].count == homeRowTiles + 1,
           "a store's row holds its first games");
    expect(folderOf(shelf.items.back()).has_value(), "and the store to open for the rest");
}

void anEmptyLibraryOffersToAdd() {
    Page page;
    page.games.clear();
    expect(spelled(page.shown()) == std::vector<std::string>{"Add to the library: +"},
           "with nothing to show, the add tiles");
    page.sources[0].availability = Availability::Loading;
    expect(page.shown().items.empty(), "but nothing while a store still loads");
}

void aPageIsByKind() {
    Page page;
    static_cast<void>(page.shown());
    static_cast<void>(page.browser.cycle(1));
    const RowedShelf library = page.shown();
    const std::vector<std::string> rows = spelled(library);
    expect(has(rows, "Stores: [Steam], +") && has(rows, "Consoles: [GameCube]") &&
               has(rows, "Add to the library: +"),
           "Library is its folders by kind");
    expect(std::ranges::all_of(library.rows, &ShelfRow::wraps), "which go on in lines");

    page.browser.open(Launcher{.source = Source::Steam, .games = 2}, 0);
    const std::vector<std::string> steam = spelled(page.shown());
    expect(steam.size() == 1 && steam[0].starts_with("Steam: "),
           "a store's page is its games, under its name");
    page.options.search = "mario";
    const std::vector<std::string> found = spelled(page.shown());
    expect(found.size() == 1 && found[0].find("mario") < found[0].find(": "),
           "a search's say what was searched");
}

void aFolderHasTheArtOfAGameInIt() {
    Page page;
    page.games[0].artwork = "hades.png";
    page.games[1].artworkWide = "celeste-wide.jpg";
    page.games[2].artwork = "sunshine.png";
    static_cast<void>(page.shown());
    static_cast<void>(page.browser.cycle(1));
    RowedShelf library = page.shown();
    expect(library.folderArt.at("launcher:steam").wide == "celeste-wide.jpg",
           "wide art comes before a cover, however long ago its game was played");
    expect(library.folderArt.at("gc").cover == "sunshine.png", "a cover stands in");
    page.games[0].artworkWide = "hades-wide.jpg";
    library = page.shown();
    expect(library.folderArt.at("launcher:steam").wide == "hades-wide.jpg",
           "of two with wide art, the one played last");
    page.games[2].artwork.clear();
    expect(!page.shown().folderArt.contains("gc"), "and none without any");
}

} // namespace

int main() try {
    homeIsRows();
    aRunningGameLeads();
    whatIsTakenOffHomeIsInNoRow();
    aLongRowEndsInItsFolder();
    anEmptyLibraryOffersToAdd();
    aPageIsByKind();
    aFolderHasTheArtOfAGameInIt();
    std::printf("shelf_rows: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
