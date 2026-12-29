// The filters over a small library: what each value lets through, the store and the place together
// on one version, and the spellings settings files keep.

#include "library/game_filter.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "library/library_query.hpp"
#include "library/shelf.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu::library;
using opensu::test::expect;
using opensu::test::need;

constexpr std::uint32_t coop = 3841;

Game game(Source source, std::string id, std::string title, bool installed) {
    Game out;
    out.source = source;
    out.id = std::move(id);
    out.title = std::move(title);
    out.installed = installed;
    return out;
}

/// A game the openSU "desk" has installed from Steam.
Game onDesk(const std::string& title) {
    Game out = game(Source::Remote, "lan:desk:" + title, title, true);
    out.hostId = "desk";
    out.hostName = "Desk";
    out.remote.platform = "Steam";
    out.remote.source = key(Source::Steam);
    return out;
}

/// Both is installed here from Steam, owned on GOG, and on the desk; Away is on the desk and owned
/// here; Bought is on no device; Kart is a ROM.
std::vector<Game> games() {
    std::vector<Game> out{
        game(Source::Steam, "steam:1", "Both", true),
        game(Source::Gog, "gog:1", "Both", false),
        onDesk("Both"),
        game(Source::Steam, "steam:2", "Away", false),
        onDesk("Away"),
        game(Source::Gog, "gog:3", "Bought", false),
        game(Source::Rom, "rom:kart", "Kart", true),
    };
    out.front().tags = {coop};
    out.back().sourceId = "gc";
    return out;
}

/// The titles `filter` leaves on the shelf, each once.
std::vector<std::string> shown(const GameFilter& filter, const PlayerFolders& folders = {}) {
    ViewOptions options;
    options.filter = filter;
    options.sort = SortKey::Name;
    std::vector<std::string> out;
    for (const Game& each : applyOptions(games(), {}, options, HiddenGames{}, folders).games) {
        if (out.empty() || out.back() != each.title) {
            out.push_back(each.title);
        }
    }
    return out;
}

using Titles = std::vector<std::string>;

void whereAGameIsInstalled() {
    expect(shown({.where = Where::Here}) == Titles{"Both", "Kart"},
           "installed here leaves out a game that only streams");
    expect(shown({.where = Where::Elsewhere}) == Titles{"Away"},
           "on another device leaves out a game that is here as well");
    expect(shown({.where = Where::Nowhere}) == Titles{"Bought"},
           "not installed leaves out a game another device has");
}

void theStoreIsThatOfTheSameVersion() {
    expect(shown({.where = Where::Here, .source = "launcher:steam"}) == Titles{"Both"},
           "installed here from Steam");
    expect(shown({.where = Where::Here, .source = "launcher:gog"}).empty(),
           "a game installed from Steam and only owned on GOG is not installed here from GOG");
    expect(shown({.where = Where::Elsewhere, .source = "launcher:steam"}) == Titles{"Away"},
           "a paired device's Steam games are Steam games on another device");
    expect(shown({.source = "launcher:lan:desk"}) == Titles{"Away", "Both"},
           "a device's name shows that device's games");
    expect(shown({.source = "gc"}) == Titles{"Kart"}, "a console shows its ROMs");
}

void tagsAndFavouritesAreTheGames() {
    expect(shown({.source = "launcher:gog", .tag = coop}) == Titles{"Both"},
           "a tag only the Steam copy carries holds for the GOG one");
    PlayerFolders folders;
    folders.add(favouritesId, gameSlot(games(), games().back()));
    expect(shown({.favourites = true}, folders) == Titles{"Kart"},
           "a game the player made a favourite by hand is one");
}

void aFolderHoldsWhatTheShelfShows() {
    const std::vector<Game> all = games();
    for (const GameFilter& filter :
         {GameFilter{.where = Where::Here}, GameFilter{.where = Where::Elsewhere},
          GameFilter{.where = Where::Nowhere, .source = "launcher:gog"}, GameFilter{.tag = coop}}) {
        PlayerFolders folders;
        const std::string id = need(folders.create("These", {}, filter), "the folder is made");
        const std::size_t held = playerFolderShelf(all, folders, id).size();
        expect(held == shown(filter).size() &&
                   held == countHeld(all, filter, HiddenGames{}, folders),
               "a folder of a filter holds the games the shelf shows with it");
    }
}

void changingWhatFillsAFolder() {
    const std::vector<Game> all = games();
    const GameSlot kart = gameSlot(all, all.back());
    const GameSlot both = gameSlot(all, all.front());
    PlayerFolders folders;
    const std::string id = need(folders.create("Mine", {}, {.where = Where::Here}), "made");
    folders.take(id, both);
    folders.add(id, gameSlot(all, all.at(5)));
    expect(folders.setFilter(id, {.source = "launcher:steam"}) && !folders.holds(id, kart),
           "a folder is filled by another filter");
    expect(!folders.holds(id, both) && folders.holds(id, gameSlot(all, all.at(5))),
           "and what was taken out or put in by hand stays so");
    expect(!folders.setFilter(favouritesId, {.where = Where::Here}),
           "what fills Favourites cannot be changed");
}

void filesKeepTheFilter() {
    const GameFilter all{
        .where = Where::Nowhere, .source = "launcher:lan:desk", .tag = coop, .favourites = true};
    expect(gameFilterOf(spelling(all)) == all, "every value is read back as it was kept");
    expect(gameFilterOf("installed") == GameFilter{.where = Where::Here} &&
               gameFilterOf("tag:3841") == GameFilter{.tag = coop} &&
               gameFilterOf("favourite") == GameFilter{.favourites = true},
           "the folders made before keep what fills them");
    expect(gameFilterOf("") == GameFilter{} && !gameFilterOf("tag:x") && !gameFilterOf("bogus"),
           "text that is no filter is refused, not read as every game");
}

} // namespace

int main() try {
    whereAGameIsInstalled();
    theStoreIsThatOfTheSameVersion();
    tagsAndFavouritesAreTheGames();
    aFolderHoldsWhatTheShelfShows();
    changingWhatFillsAFolder();
    filesKeepTheFilter();
    std::printf("game_filter: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
