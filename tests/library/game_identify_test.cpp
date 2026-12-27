// What a picked game file is: clues from the files around it (a version resource, steam_appid.txt,
// folder and file names) and the Steam store app each matches. The folder and file names are the
// real ones of games on the maintainer's disk; the store answers are Steam's for those names.
#include "library/game_identify.hpp"
#include "library/game_matches.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "library/titles.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
namespace identify = opensu::library::identify;
using opensu::library::own::Kind;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

void put(std::string& bytes, std::size_t at, std::uint32_t value, std::size_t width) {
    if (bytes.size() < at + width) {
        bytes.resize(at + width);
    }
    for (std::size_t i = 0; i < width; ++i) {
        bytes[at + i] = static_cast<char>((value >> (8 * i)) & 0xFFU);
    }
}

std::string utf16(const std::string& text) {
    std::string out;
    for (const char c : text) {
        out += c;
        out += '\0';
    }
    return out + std::string(2, '\0');
}

/// A PE32+ file whose one resource is a version block holding `key` = `value`.
std::string programWith(const std::string& key, const std::string& value) {
    std::string block = std::string(6, '\0') + utf16(key);
    block.resize((block.size() + 3) & ~std::size_t{3});
    const std::string text = utf16(value);
    block += text;
    put(block, 0, static_cast<std::uint32_t>(block.size()), 2);
    put(block, 2, static_cast<std::uint32_t>(text.size() / 2), 2);
    put(block, 4, 1, 2);

    constexpr std::uint32_t rva = 0x1000;
    std::string rsrc;
    // Three directory levels (type, name, language), each with one id entry, then the data entry.
    put(rsrc, 14, 1, 2);
    put(rsrc, 16, 16, 4);
    put(rsrc, 20, 0x80000000U | 0x18U, 4);
    put(rsrc, 0x18 + 14, 1, 2);
    put(rsrc, 0x18 + 16, 1, 4);
    put(rsrc, 0x18 + 20, 0x80000000U | 0x30U, 4);
    put(rsrc, 0x30 + 14, 1, 2);
    put(rsrc, 0x30 + 16, 0x409, 4);
    put(rsrc, 0x30 + 20, 0x48, 4);
    put(rsrc, 0x48, rva + 0x58, 4);
    put(rsrc, 0x4C, static_cast<std::uint32_t>(block.size()), 4);
    rsrc.resize(0x58);
    rsrc += block;

    std::string exe = "MZ";
    put(exe, 0x3C, 0x40, 4);
    put(exe, 0x40, 0x00004550U, 4);
    put(exe, 0x40 + 4, 0x8664, 2);
    put(exe, 0x40 + 6, 1, 2);
    put(exe, 0x40 + 20, 240, 2);
    put(exe, 0x40 + 24, 0x20B, 2);
    put(exe, 0x40 + 24 + 112 + 16, rva, 4);
    put(exe, 0x40 + 24 + 112 + 20, static_cast<std::uint32_t>(rsrc.size()), 4);
    const std::size_t section = 0x40 + 24 + 240;
    exe.resize(section + 40);
    exe.replace(section, 5, ".rsrc");
    put(exe, section + 8, static_cast<std::uint32_t>(rsrc.size()), 4);
    put(exe, section + 12, rva, 4);
    put(exe, section + 16, static_cast<std::uint32_t>(rsrc.size()), 4);
    put(exe, section + 20, 0x200, 4);
    exe.resize(0x200);
    return exe + rsrc;
}

fs::path file(const fs::path& path, const std::string& bytes = "MZ") {
    fs::create_directories(path.parent_path());
    std::ofstream{path, std::ios::binary} << bytes;
    return path;
}

/// Steam's store search as it answered for these names: a term finds the apps whose titles
/// contain it, punctuation aside.
std::vector<identify::StoreApp> store(const std::string& term) {
    const std::vector<identify::StoreApp> apps{
        {"1245620", "ELDEN RING"},
        {"2622380", "ELDEN RING NIGHTREIGN"},
        {"1627720", "Lies of P"},
        {"2848330", "Lies of P: Overture"},
        {"1903340", "Clair Obscur: Expedition 33"},
        {"3228520", "Clair Obscur: Expedition 33 \xE2\x80\x93 Deluxe Edition Upgrade"},
        {"2050650", "Resident Evil 4"},
        {"254700", "Resident Evil 4 (2005)"},
        {"1599660", "Sackboy\xE2\x84\xA2: A Big Adventure"},
        {"1177980", "Little Kitty, Big City"},
        {"1262560", "Need for Speed\xE2\x84\xA2 Most Wanted"},
        {"1240440", "De:Void"},
    };
    const std::string key = opensu::library::titleKey(term);
    std::vector<identify::StoreApp> found;
    for (const identify::StoreApp& app : apps) {
        if (!key.empty() && opensu::library::titleKey(app.title).find(key) != std::string::npos) {
            found.push_back(app);
        }
    }
    return found;
}

void versionResourceIsRead(const fs::path& dir) {
    const fs::path elden = file(dir / "eldenring.exe", programWith("ProductName", "ELDEN RING"));
    expect(identify::versionName(elden) == "ELDEN RING", "ProductName from the version resource");
    const fs::path bootstrap =
        file(dir / "LOP.exe", programWith("ProductName", "BootstrapPackagedGame"));
    expect(identify::versionName(bootstrap).empty(), "an engine's placeholder name is no name");
    expect(identify::versionName(file(dir / "XMen2.exe")).empty(), "no resource, no name");
}

void fileNamesAreTitles() {
    expect(identify::fileTitle("Expedition33_Steam.exe") == "Expedition33" &&
               identify::fileTitle("SandFall-Win64-Shipping.exe") == "SandFall" &&
               identify::fileTitle("nebula-reset.appimage") == "Nebula Reset" &&
               identify::fileTitle("Little Kitty, Big City.exe") == "Little Kitty, Big City" &&
               identify::fileTitle("start.sh").empty(),
           "build words dropped, separators spaced, a launcher name is no title");
    expect(identify::programName("Country-Box-linux-x86_64.AppImage") == "Country-Box" &&
               identify::programName("Bloodborne-bbport-0.7-x86_64.AppImage") ==
                   "Bloodborne-bbport" &&
               identify::programName("COGBox.AppImage") == "COGBox" &&
               identify::programName("AppRun").empty(),
           "a program keeps its own spelling, without its version and build");
}

void gamesAreIdentified(const fs::path& games) {
    struct Case {
        fs::path file;
        std::string title;
        std::string appId;
        Kind kind;
    };
    const fs::path elden =
        file(games / "ELDEN RING/Game/eldenring.exe", programWith("ProductName", "ELDEN RING"));
    const fs::path re4 =
        file(games / "Resident Evil 4/re4.exe", programWith("ProductName", "Resident Evil 4"));
    file(games / "Resident Evil 4/steam_appid.txt", "2050650\n");
    const fs::path nebula = file(games / "AppImages/nebula-reset.appimage", "ELF");
    fs::permissions(nebula, fs::perms::owner_all);
    const fs::path devoid = file(games / "Devoid/Devoid.x86_64", "ELF");
    fs::permissions(devoid, fs::perms::owner_all);
    const std::vector<Case> cases{
        {elden, "ELDEN RING", "1245620", Kind::Windows},
        {file(games / "Lies of P/LOP.exe", programWith("ProductName", "BootstrapPackagedGame")),
         "Lies of P", "1627720", Kind::Windows},
        {file(games / "Clair Obscur - Expedition 33/Sandfall/Binaries/Win64/"
                      "SandFall-Win64-Shipping.exe",
              programWith("ProductName", "Expedition 33")),
         "Clair Obscur: Expedition 33", "1903340", Kind::Windows},
        {re4, "Resident Evil 4", "2050650", Kind::Windows},
        {file(games / "Sackboy - A Big Adventure/Sackboy.exe",
              programWith("ProductName", "Sackboy")),
         "Sackboy: A Big Adventure", "1599660", Kind::Windows},
        {file(games / "Little Kitty, Big City/Little Kitty, Big City.exe"),
         "Little Kitty, Big City", "1177980", Kind::Windows},
        {file(games / "X-Men Legends II/XMen2.exe"), "X-Men Legends II", "", Kind::Windows},
        {file(games / "Need For Speed Most Wanted Remaster Edition/speed.exe"),
         "Need For Speed Most Wanted Remaster Edition", "", Kind::Windows},
        {nebula, "Nebula Reset", "", Kind::AppImage},
#if !defined(_WIN32)
        // A program without an extension runs only where files carry an execute bit.
        {devoid, "Devoid", "", Kind::Native},
#endif
    };
    for (const Case& each : cases) {
        const identify::Guess guess = identify::identify(each.file, &store);
        if (guess.title != each.title || guess.steamAppId != each.appId ||
            guess.kind != each.kind) {
            std::fprintf(stderr, "%s: %s (%s) from %s\n", each.file.string().c_str(),
                         guess.title.c_str(), guess.steamAppId.c_str(), guess.from.c_str());
        }
        expect(guess.title == each.title && guess.steamAppId == each.appId &&
                   guess.kind == each.kind,
               "each game is what its files and the store say");
    }

    const identify::Guess offline = identify::identify(elden, [](const std::string&) {
        return std::vector<identify::StoreApp>{};
    });
    expect(offline.title == "ELDEN RING" && offline.steamAppId.empty() &&
               offline.from == "the folder's name",
           "without the store, the best clue is the title");
    const identify::Guess appIdOnly = identify::identify(re4, [](const std::string&) {
        return std::vector<identify::StoreApp>{};
    });
    expect(appIdOnly.steamAppId == "2050650", "steam_appid.txt gives the app without the store");
}

void aGogGameIsNotItsDlc(const fs::path& games) {
    const fs::path folder = games / "The Smurfs - Dreams";
    const fs::path exe = file(folder / "Smurf_DreamsGOG.exe");
    file(folder / "goggame-1562352553.info",
         R"({"gameId": "1562352553", "rootGameId": "1882505557", "name": "The Smurfs - Cosmic"})");
    file(folder / "goggame-1882505557.info",
         R"({"gameId": "1882505557", "rootGameId": "1882505557", "name": "The Smurfs - Dreams"})");
    file(folder / "goggame-1945835509.info",
         R"({"gameId": "1945835509", "rootGameId": "1882505557", "name": "The Smurfs - Deluxe"})");
    const identify::Clues clues = identify::cluesOf(exe, games);
    expect(!clues.names.empty() && clues.names.front().name == "The Smurfs - Dreams",
           "a GOG game is named by its own info, not a DLC's beside it");
}

void foldersThatNameAGame() {
    using opensu::library::identify::mayNameAGame;
    expect(mayNameAGame("C:/Games/Dino Crisis 2"), "a folder on C: names a game");
    expect(mayNameAGame("D:/Dino Crisis 2"), "and one at a drive's root");
    expect(!mayNameAGame("D:/"), "a drive does not");
    expect(!mayNameAGame("C:/Users"), "nor what holds the homes");
    expect(!mayNameAGame("C:/Users/player"), "nor a home");
    expect(mayNameAGame("C:/Users/player/Games/Dino"), "a folder in a home does");
    expect(mayNameAGame("/mnt/games/Dino"), "and one deep enough here");
    expect(!mayNameAGame("/home/player"), "a home here does not");
    expect(!mayNameAGame("/home"), "nor what holds them");
}

void sameTitleIsExact() {
    using opensu::library::identify::sameTitle;
    using opensu::library::identify::StoreApp;
    const std::vector<StoreApp> apps{{"1", "Dino Crisis 2 Soundtrack"},
                                     {"2", "Dino Crisis\xE2\x84\xA2 2"}};
    expect(sameTitle(apps, "DINO CRISIS 2").value_or(StoreApp{}).appId == "2",
           "trademark signs and case do not count");
    expect(!sameTitle(apps, "Dino Crisis"), "a near title is no match");
    expect(!sameTitle(apps, "!!"), "a title of nothing matches nothing");
    const std::vector<StoreApp> others{{"3", "De:Void"}, {"4", "Baldur's Gate 3"}};
    expect(!sameTitle(others, "Devoid"), "a title whose words differ is another game");
    expect(sameTitle(others, "Baldurs Gate 3").value_or(StoreApp{}).appId == "4",
           "an apostrophe a file name leaves out does not split a word");
}

void storeAnswersAreRead() {
    const std::vector<identify::StoreApp> apps = identify::parseStoreSearch(
        R"({"total":2,"items":[{"type":"app","name":"Lies of P","id":1627720},)"
        R"({"type":"sub","name":"Bundle","id":5},{"type":"app","name":"Lies of P: Overture",)"
        R"("id":2848330}]})");
    expect(apps == std::vector<identify::StoreApp>{{"1627720", "Lies of P"},
                                                   {"2848330", "Lies of P: Overture"}},
           "apps only, ids as text");
    expect(identify::parseStoreSearch("<html>").empty(), "a page that is not an answer is none");
    expect(identify::storeSearchUrl("Clair Obscur - Expedition 33") ==
               "https://store.steampowered.com/api/storesearch/"
               "?term=Clair%20Obscur%20Expedition%2033&l=english&cc=US",
           "punctuation is dropped from the term, which Steam's search needs");
}

void releaseYearsAreRead() {
    namespace matches = opensu::library::matches;
    expect(matches::releaseDateUrl("2050650") ==
               "https://store.steampowered.com/api/appdetails?appids=2050650&filters=release_date",
           "only the release date is asked for");
    expect(matches::parseReleaseYear(R"({"2050650":{"success":true,"data":{"release_date":)"
                                     R"({"coming_soon":false,"date":"23 Mar, 2023"}}}})",
                                     "2050650") == "2023",
           "the year of the day it came out");
    expect(matches::parseReleaseYear(R"({"9":{"success":true,"data":{"release_date":)"
                                     R"({"coming_soon":true,"date":"Q1 2027"}}}})",
                                     "9") == "2027",
           "a coming game's year");
    expect(matches::parseReleaseYear(R"({"9":{"success":true,"data":{"release_date":)"
                                     R"({"coming_soon":true,"date":"To be announced"}}}})",
                                     "9")
                   .empty() &&
               matches::parseReleaseYear(R"({"9":{"success":false}})", "9").empty() &&
               matches::parseReleaseYear("<html>", "9").empty(),
           "no year, a refused app or a page that is not an answer is none");
    expect(matches::basicDetailsUrl("1145360") ==
               "https://store.steampowered.com/api/appdetails?appids=1145360&filters=basic",
           "the name comes with the basic facts");
    expect(matches::parseAppName(R"({"1145360":{"success":true,"data":{"name":"Hades"}}})",
                                 "1145360") == "Hades",
           "the app's name");
    expect(matches::parseAppName(R"({"9":{"success":false}})", "9").empty(),
           "a refused app has no name");
}

void aNameIsShortenedWordByWord() {
    namespace matches = opensu::library::matches;
    expect(matches::shorterNames("Super Metroid ") ==
               std::vector<std::string>{"Super Metroid", "Super"},
           "the whole name comes before it without its last word");
    expect(matches::shorterNames("Celeste") == std::vector<std::string>{"Celeste"},
           "one word is tried once");
    expect(matches::shorterNames("  ").empty(), "no words, nothing to search");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "game-identify"};
    versionResourceIsRead(scratch.path() / "programs");
    fileNamesAreTitles();
    gamesAreIdentified(scratch.path() / "Games");
    aGogGameIsNotItsDlc(scratch.path() / "Gog");
    foldersThatNameAGame();
    sameTitleIsExact();
    storeAnswersAreRead();
    releaseYearsAreRead();
    aNameIsShortenedWordByWord();
    std::printf("game_identify: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
