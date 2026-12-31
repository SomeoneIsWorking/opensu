// A port and its game as one entry: the shipped list, the player's own pick, and a port that holds
// several games, over a library with ROMs, store games and added ones.
#include "library/named_art.hpp"
#include "library/port_games.hpp"
#include "library/titles.hpp"
#include "support/test_main.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

using opensu::library::applyPorts;
using opensu::library::Game;
using opensu::library::gameTitles;
using opensu::library::KnownPorts;
using opensu::library::PortPicks;
using opensu::library::Source;
using opensu::library::splitPorts;
using opensu::library::TitleCopies;

void expect(bool condition, const std::string& what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what.c_str());
        std::exit(1);
    }
}

Game rom(const std::string& system, const std::string& title) {
    Game out;
    out.source = Source::Rom;
    out.sourceId = system;
    out.id = "rom:/roms/" + system + "/" + title;
    out.title = title;
    out.installed = true;
    out.file = "/roms/" + system + "/" + title + ".chd";
    return out;
}

Game own(const std::string& id, const std::string& title, bool appImage = false) {
    Game out;
    out.source = Source::Own;
    out.sourceId = id;
    out.id = "own:" + id;
    out.title = title;
    out.installed = true;
    out.appImage = appImage;
    return out;
}

/// The ids of the versions of the game `id` is one of, sorted.
std::vector<std::string> versionsOf(const std::vector<Game>& games, const std::string& id) {
    for (const auto& title : gameTitles(games)) {
        std::vector<std::string> ids;
        ids.reserve(title.copies.size());
        for (const Game* copy : title.copies) {
            ids.push_back(copy->id);
        }
        if (std::ranges::find(ids, id) != ids.end()) {
            std::ranges::sort(ids);
            return ids;
        }
    }
    return {};
}

const Game& find(const std::vector<Game>& games, const std::string& id) {
    const auto found = std::ranges::find(games, id, &Game::id);
    expect(found != games.end(), "no " + id);
    return *found;
}

/// Each port in a list of its own title and the title its game has as a dump or in a store.
void testKnownPorts(const KnownPorts& known) {
    const std::vector<std::pair<std::string, std::string>> pairs{
        {"Luigi's Mansion 3 (Hotel Luigi)", "Luigi\xE2\x80\x99s Mansion 3"},
        {"COGBox (Gears of War)", "Gears of War"},
        {"Schmidt (Super Metroid)", "Super Metroid"},
        {"Wind Waker HD", "The Legend of Zelda - The Wind Waker HD"},
        {"The Legend of Zelda: Tears of the Kingdom", "Tears of the Kingdom"},
        {"Dusklight", "The Legend of Zelda - Twilight Princess"},
        {"CTR: Crash Team Racing Revamped", "CTR - Crash Team Racing"},
        {"Toy Story 2 Revamped", "Disney-Pixar Toy Story 2 - Buzz Lightyear to the Rescue!"},
        {"C-12: Final Resistance Revamped", "C-12 - Final Resistance"},
        {"Tekken 3 Revamped", "Tekken 3"},
    };
    for (const auto& [port, title] : pairs) {
        std::vector<Game> games{own("1", port), rom("any", title), rom("any", "Another Game")};
        applyPorts(games, known, {});
        expect(gameTitles(games).size() == 2 && versionsOf(games, "own:1").size() == 2,
               std::string{port}.append(" is a version of ").append(title));
        expect(TitleCopies{games}.top(games[0])->source == Source::Rom || !games[0].portTitled,
               port + "'s name leads the tile only as the player's default");
    }
    std::vector<Game> apart{own("1", "Wind Waker HD"),
                            rom("gc", "The Legend of Zelda - The Wind Waker")};
    applyPorts(apart, known, {});
    expect(gameTitles(apart).size() == 2, "a remaster is not the game it remasters");
}

void testNames(const KnownPorts& known) {
    std::vector<Game> games{own("1", "Luigi's Mansion 3 (Hotel Luigi)"),
                            own("2", "The Legend of Zelda: Tears of the Kingdom"),
                            rom("switch", "Tears of the Kingdom")};
    applyPorts(games, known, {});
    expect(games[0].portName == "Hotel Luigi", "a port is called by its own name");
    expect(games[1].portName.empty(), "a game under another spelling has no name of its own");
    std::vector<Game> plugin{own("1", "x")};
    plugin[0].source = Source::Steam;
    plugin[0].versionOf = "Harbour";
    applyPorts(plugin, known, {});
    expect(plugin[0].versionOf == "Harbour" && plugin[0].portName == "x",
           "what a source says of its port stands");
}

void testPicks(const KnownPorts& known) {
    std::vector<Game> games{own("7", "Moonglow"), rom("n64", "Harbour Kart"), own("8", "Schmidt"),
                            rom("snes", "Super Metroid")};
    PortPicks picks;
    applyPorts(games, known, picks);
    expect(versionsOf(games, "own:7").size() == 1, "an unknown port stands alone");
    picks.set("own:7", "Harbour Kart");
    picks.set("own:8", "");
    applyPorts(games, known, picks);
    expect(versionsOf(games, "own:7").size() == 2 && games[0].portName == "Moonglow",
           "the player's pick joins it to its game under its own name");
    expect(versionsOf(games, "own:8").size() == 1, "and keeps a known port apart");
    applyPorts(games, known, {});
    expect(versionsOf(games, "own:7").size() == 1 && versionsOf(games, "own:8").size() == 2,
           "without the pick each is as before");
}

void testSeveral(const KnownPorts& known) {
    std::vector<Game> games = splitPorts({own("5", "Spyro Classic Collection", true),
                                          own("6", "Crash Bandicoot Classic Collection")},
                                         known);
    games.push_back(rom("psx", "Spyro the Dragon"));
    games.push_back(rom("psx", "Spyro 2 - Ripto's Rage!"));
    games.push_back(rom("psx", "Crash Bandicoot - Warped"));
    applyPorts(games, known, {});
    applyPorts(games, known, {});
    expect(versionsOf(games, "own:5") ==
               std::vector<std::string>{"own:5", "rom:/roms/psx/Spyro the Dragon"},
           "a port of several games is a version of the first");
    const Game& second = find(games, "own:5#spyro2riptosrage");
    expect(versionsOf(games, second.id).size() == 2 && second.portName == "Classic Collection" &&
               second.sourceId == "5",
           "and of the next, called by the port's label");
    expect(second.portDisc == "/roms/psx/Spyro 2 - Ripto's Rage!.chd",
           "which it starts from its disc");
    expect(find(games, "own:5#spyroyearofthedragon").portDisc.empty(),
           "a game whose disc is not here starts the port alone");
    const Game& warped = find(games, "own:6#crashbandicoot3warped");
    expect(versionsOf(games, warped.id).size() == 2, "whatever the dump calls it");
    expect(warped.portDisc.empty(), "a port run from a script is given no disc");
}

/// One AppImage with two games: under each by the name of the port, never a tile of its own.
void testCountryBox(const KnownPorts& known) {
    const std::string freeze = "Donkey Kong Country Tropical Freeze";
    const std::string returns = "Donkey Kong Country Returns HD";
    const auto entry = [](const std::string& id, const std::string& title, const std::string& arg) {
        Game out = own(id, title, true);
        out.file = "/Games/Country-Box/Country-Box-linux-x86_64.AppImage";
        out.launch.program = out.file;
        if (!arg.empty()) {
            out.launch.args = {arg};
        }
        return out;
    };
    std::vector<Game> two{entry("12", "Donkey Kong Country: Tropical Freeze", "--freeze"),
                          entry("13", returns, "--returns")};
    std::vector<Game> bare{entry("Country-Box", "Country-Box", "")};
    for (std::vector<Game>* added : {&two, &bare}) {
        std::vector<Game> games = splitPorts(*added, known);
        games.push_back(rom("switch", freeze));
        games.push_back(rom("switch", returns));
        applyPorts(games, known, {});
        expect(gameTitles(games).size() == 2, "a port of two games makes no third tile");
        for (const auto& [title, arg] :
             {std::pair{freeze, "--freeze"}, std::pair{returns, "--returns"}}) {
            const std::string id = "rom:/roms/switch/" + title;
            const std::vector<std::string> ids = versionsOf(games, id);
            expect(ids.size() == 2, "it stands beside the ROM of " + title);
            const Game& port = find(games, ids.front());
            expect(port.launch.args == std::vector<std::string>{arg}, "and starts " + title);
        }
    }
}

/// What a port says of itself goes before the list, the player's pick before both.
void testDeclared(const KnownPorts& known) {
    Game kart = own("1", "Moonglow");
    kart.declares.game = "Harbour Kart";
    kart.declares.label = "Revamped";
    Game plain = own("2", "Harbour Kart Reborn");
    plain.declares.game = "Harbour Kart";
    std::vector<Game> games{kart, plain, rom("n64", "Harbour Kart"), rom("n64", "Alpha")};
    applyPorts(games, known, {});
    expect(versionsOf(games, "own:1").size() == 3 && games[0].portName == "Revamped",
           "a port joins the game its box art names, called by its label");
    expect(games[1].portName.empty(), "one without a label is called by what it runs on");
    PortPicks picks;
    picks.set("own:1", "Alpha");
    applyPorts(games, known, picks);
    expect(versionsOf(games, "own:1") == std::vector<std::string>{"own:1", "rom:/roms/n64/Alpha"},
           "the player's pick wins over it");
    Game art = own("3", "Moonglow");
    art.boxArt = "n64/Harbour Kart";
    std::vector<Game> picked{art, rom("n64", "Harbour Kart")};
    applyPorts(picked, known, {});
    expect(versionsOf(picked, "own:3").size() == 1, "box art the player picked joins nothing");
}

void testDeclaredSeveral(const KnownPorts& known) {
    Game several = own("5", "Spyro Classic Collection", true);
    several.launch.program = "/ports/spyro";
    several.boxArt = "psx/Spyro the Dragon (USA)";
    several.declares = {.game = "Spyro the Dragon",
                        .label = "Classics",
                        .games = "spyro1:psx/Spyro the Dragon (USA);"
                                 "spyro2:psx/Spyro 2 - Ripto's Rage! (USA);",
                        .online = "spyro1:many;spyro2:2",
                        .mods = "spyro2:/s2/mods.json"};
    std::vector<Game> games = splitPorts({several}, known);
    games.push_back(rom("psx", "Spyro 2 - Ripto's Rage!"));
    applyPorts(games, known, {});
    expect(games.size() == 3, "a port holds the games it says, whatever the list knows");
    const Game& second = find(games, "own:5#spyro2riptosrage");
    expect(second.launch.args == std::vector<std::string>{"--title", "spyro2"} &&
               second.portDisc.empty() && second.portName == "Classics" &&
               second.boxArt == "psx/Spyro 2 - Ripto's Rage! (USA)" &&
               versionsOf(games, second.id).size() == 2,
           "each starts by its slug, with its own box art, beside its game");
    expect(second.onlinePlayers == 2 && find(games, "own:5").onlinePlayers == 0,
           "Play online is offered for the game it is said of alone");
    expect(second.modRules == "/s2/mods.json" && find(games, "own:5").modRules.empty(),
           "and so are its mods");
    Game single = own("6", "Crossing");
    single.declares.online = "4";
    expect(splitPorts({single}, known).front().onlinePlayers == 4, "or for a port of one game");
    several.declares.games = "spyro1 psx";
    expect(splitPorts({several}, KnownPorts{}).size() == 1, "what is not written so is not read");
}

void testNamedArt() {
    using opensu::library::namedArt;
    using opensu::library::namedArtTitle;
    using Kind = opensu::library::NamedArt::Kind;
    const auto steam = namedArt("steam/1160220/Paradise Killer/2");
    expect(steam && steam->kind == Kind::Steam && steam->of == "1160220" &&
               steam->title == "Paradise Killer/2",
           "a store's art splits at its first two slashes");
    const auto grid = namedArt("steamgriddb/5247");
    expect(grid && grid->kind == Kind::SteamGridDb && grid->title.empty() &&
               namedArtTitle("steamgriddb/5247").empty(),
           "without a title it is art only");
    expect(namedArtTitle("psx/Mega Man X4 (USA)") == "Mega Man X4", "box art is a dump's name");
    expect(!namedArt("steam/Hades") && !namedArt("steamgriddb/") && !namedArt("Hades"),
           "nothing else is art");
}

void testCandidates() {
    std::vector<Game> games{own("1", "Twilight Dusk Princess"), rom("n64", "Alpha"),
                            rom("gc", "The Legend of Zelda - Twilight Princess"),
                            rom("gc", "The Princess")};
    const std::vector<std::string> titles = opensu::library::portCandidates(games, games[0]);
    expect(titles == std::vector<std::string>{"The Legend of Zelda - Twilight Princess",
                                              "The Princess", "Alpha"},
           "the likely games come first, the port itself not at all");
}

} // namespace

int main() try {
    const KnownPorts known = KnownPorts::shipped(OPENSU_ASSETS_DIR);
    testKnownPorts(known);
    testNames(known);
    testPicks(known);
    testSeveral(known);
    testCountryBox(known);
    testDeclared(known);
    testDeclaredSeveral(known);
    testNamedArt();
    testCandidates();
    std::printf("port games: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
