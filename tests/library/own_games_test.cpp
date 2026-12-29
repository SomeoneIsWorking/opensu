// The player's own games: the records kept in openSU's data dir (ids never given twice), what
// a file is and the entry a picked one stands for, the launch each kind gets (an added .exe through
// `wine::prepare` in its own prefix), and the imports from Steam's shortcuts.vdf and Lutris's
// pga.db, both read only.
#include "library/own_games.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <sqlite3.h>

#include "library/game_folder.hpp"
#include "library/lutris_games.hpp"
#include "library/steam_shortcuts.hpp"
#include "library/wine.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "vdf/binary.hpp"

namespace {

namespace fs = std::filesystem;
namespace folder = opensu::library::folder;
namespace own = opensu::library::own;
namespace wine = opensu::library::wine;
using opensu::library::Game;
using opensu::library::Source;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

fs::path file(const fs::path& path, const std::string& text, bool executable) {
    fs::create_directories(path.parent_path());
    std::ofstream{path} << text;
    fs::permissions(path, executable ? fs::perms::owner_all
                                     : fs::perms::owner_read | fs::perms::owner_write);
    return path;
}

void recordsKeepEntries(const fs::path& dir) {
    const own::Records records{own::recordsFile(dir)};
    expect(records.all().empty(), "no file is no games");
    const std::string first = records.add({.id = {}, .title = "A", .file = dir / "a"});
    const std::string second = records.add({.id = {}, .title = "B", .file = dir / "b"});
    expect(first == "1" && second == "2", "ids count up");
    expect(records.rename("1", "Alpha") && records.setFile("2", dir / "c"), "edits find entries");
    expect(!records.rename("9", "x") && !records.remove("9"), "an unknown id changes nothing");
    expect(records.remove("2"), "an entry is removed");
    const std::string third = records.add({.id = {}, .title = "C", .file = dir / "d"});
    expect(third == "3", "a removed game's id is never given again");
    records.add({.id = {}, .title = "D", .file = dir / "e", .steamAppId = "1245620"});
    const std::vector<own::Entry> all = records.all();
    expect(all.size() == 3 && all[0].title == "Alpha" && all[1].id == "3" &&
               all[2].steamAppId == "1245620" && own::gameOf(all[2]).artworkKey == "1245620",
           "the file reads back, the Steam app id as the game's artwork key");

    std::ofstream{own::recordsFile(dir)} << "[1, 2]";
    bool threw = false;
    try {
        static_cast<void>(records.all());
    } catch (const std::runtime_error&) {
        threw = true;
    }
    expect(threw, "a file that is not a list of games is an error, not an empty library");
}

void filesAreKnownAndTitled(const fs::path& dir) {
    const fs::path program = file(dir / "Celeste/Celeste", "x", true);
    const fs::path data = file(dir / "Celeste/data.bin", "x", false);
    const fs::path script = file(dir / "Some Game/start.sh", "#!/bin/bash\n", false);
    const fs::path appimage = file(dir / "Tool.AppImage", "x", false);
    const fs::path exe = file(dir / "Win/Hollow.EXE", "MZ", false);
    expect(own::kindOf(program) == own::Kind::Native && own::kindOf(script) == own::Kind::Script &&
               own::kindOf(appimage) == own::Kind::AppImage &&
               own::kindOf(exe) == own::Kind::Windows,
           "each kind by extension and execute bit");
    expect(!own::kindOf(data) && !own::kindOf(dir), "a data file and a folder are not games");
    expect(own::refusal(program).empty() && !own::refusal(data).empty() &&
               !own::refusal(dir / "missing").empty(),
           "only a game file is accepted");
    const fs::path entry = file(dir / "Desktop/devoid.desktop",
                                "[Desktop Entry]\nType=Application\nName=Devoid\nPath=/g/devoid\n"
                                "Exec=sh -c \"exec godot --path .\"\nIcon=devoid\n",
                                false);
    const fs::path broken =
        file(dir / "Desktop/broken.desktop", "[Desktop Entry]\nType=Application\n", false);
    std::string refused;
    const std::optional<own::Entry> shortcut = own::pickedEntry(entry, refused);
    expect(shortcut && shortcut->title == "Devoid" && shortcut->file == entry &&
               shortcut->origin == own::Origin::File && shortcut->originId.empty() &&
               shortcut->workingDirectory == "/g/devoid" && shortcut->command.size() == 3,
           "a picked shortcut is its entry, its own file's");
    const std::optional<own::Entry> plain = own::pickedEntry(program, refused);
    expect(plain && plain->file == program && plain->title.empty(), "a program is itself");
    expect(!own::pickedEntry(broken, refused) && !refused.empty(),
           "a shortcut that starts nothing is refused");
    refused.clear();
    expect(!own::pickedEntry(data, refused) && refused == own::refusal(data),
           "and a file no game is, with its refusal");
}

void launchesFollowTheKind(const fs::path& dir) {
    const fs::path program = file(dir / "Native/game.x86_64", "x", true);
    Game native = own::gameOf({.id = "1", .title = "Native", .file = program});
    expect(native.id == "own:1" && native.source == Source::Own && native.installed,
           "an entry is an installed game of its own source");
    expect(native.launch.program == program.string() && native.launch.args.empty() &&
               native.launch.workingDirectory == program.parent_path(),
           "a program starts itself in its folder");

    const fs::path script = file(dir / "Script/run.sh", "#!/usr/bin/env bash\necho\n", false);
    const Game scripted = own::gameOf({.id = "2", .title = "S", .file = script});
    expect(scripted.launch.program == "/usr/bin/env" &&
               scripted.launch.args == std::vector<std::string>{"bash", script.string()},
           "a script that is not executable runs through its #! interpreter");

    const fs::path appimage = file(dir / "App.AppImage", "x", false);
    const Game blocked = own::gameOf({.id = "3", .title = "App", .file = appimage});
    expect(blocked.launch.empty() && !blocked.unavailable.empty(),
           "an AppImage that is not executable says so instead of starting");

    const Game gone = own::gameOf({.id = "4", .title = "Gone", .file = dir / "gone"});
    expect(gone.installed && gone.launch.empty() &&
               gone.unavailable.find("Change file") != std::string::npos,
           "a file that is gone points at Change file");

    const Game unknown = own::gameOf({.id = "5",
                                      .title = "L",
                                      .file = {},
                                      .origin = own::Origin::Lutris,
                                      .originId = "7",
                                      .startUnknown = true});
    expect(unknown.installed && unknown.launch.empty() &&
               unknown.unavailable.find("Lutris") != std::string::npos &&
               unknown.unavailable.find("Change file") != std::string::npos,
           "a game imported with only Lutris's id says what is missing");

    const fs::path flatpak = file(dir / "org.srb2.SRB2.desktop", "x", false);
    const Game sandboxed =
        own::gameOf({.id = "6",
                     .title = "SRB2",
                     .file = flatpak,
                     .command = {"/usr/bin/flatpak", "run", "--branch=stable", "--arch=x86_64",
                                 "--command=release.sh", "org.srb2.SRB2"}});
    expect(sandboxed.processHint == "org.srb2.SRB2",
           "a Flatpak game is watched by its app id, which its sandboxed processes carry");
    const Game shortcut = own::gameOf(
        {.id = "7", .title = "D", .file = flatpak, .command = {"/usr/bin/godot", "--path", "."}});
    expect(shortcut.processHint == "godot", "another shortcut is watched by its program");
    const fs::path box = file(dir / "Country-Box-linux-x86_64.AppImage", "x", true);
    const Game boxed = own::gameOf({.id = "9",
                                    .title = "Tropical Freeze",
                                    .file = box,
                                    .command = {"env", "A=1", box.string(), "--freeze"}});
    expect(boxed.appImage && own::programOf(boxed) == "Country-Box",
           "an AppImage started by a command is one, and names the program");
    const auto hintOfLine = [&flatpak](const std::string& line) {
        return own::gameOf(
                   {.id = "8", .title = "S", .file = flatpak, .command = {"sh", "-c", line}})
            .processHint;
    };
    expect(hintOfLine("dotnet build D.csproj >/dev/null && exec /opt/Godot_v4 --path .") ==
               "Godot_v4",
           "a shell's line is watched by the program it ends in, not as sh");
    expect(hintOfLine("cd /g; LANG=C ./game.x86_64 -w &") == "game.x86_64",
           "past its variables, one left in the background too");
    expect(hintOfLine("exec flatpak run org.srb2.SRB2") == "org.srb2.SRB2",
           "and a Flatpak it starts by its app id");
}

void windowsRunsInItsOwnPrefix(const fs::path& dir) {
    const fs::path exe = file(dir / "Win/Game.exe", "MZ", false);
    const fs::path runner = file(dir / "runners/wine", "#!/bin/sh\n", true);
    const fs::path data = dir / "data";
    Game game = own::gameOf({.id = "6", .title = "Win", .file = exe});
    expect(game.windowsInstall, "an .exe runs under Wine");
    const wine::Choice plain{.found = {{"System Wine", runner}}, .dataDir = data};
    const wine::Prepared prepared = wine::prepare(game, plain);
    const fs::path prefix = data / "wine-prefixes/own-6";
    expect(prepared.refusal.empty() && game.launch.program == runner.string() &&
               game.launch.args == std::vector<std::string>{exe.string()} &&
               game.launch.workingDirectory == exe.parent_path(),
           "plain Wine starts the .exe itself in its folder");
    expect(prepared.environment == std::vector<std::string>{"WINEPREFIX=" + prefix.string(),
                                                            "WINEDLLOVERRIDES=mscoree,mshtml="} &&
               fs::is_directory(prefix),
           "in the game's own prefix, never the shared one");

    const fs::path build = dir / "GE-Proton11-5";
    const fs::path protonWine = file(build / "files/bin/wine", "#!/bin/sh\n", true);
    file(build / "proton", "#!/bin/sh\n", true);
    const fs::path umu = file(dir / "umu-run", "#!/bin/sh\n", true);
    Game proton = own::gameOf({.id = "7", .title = "Win", .file = exe});
    const wine::Choice viaUmu{.found = {{.name = "GE-Proton11-5",
                                         .wine = protonWine,
                                         .proton = build,
                                         .origin = wine::Origin::OpenSU}},
                              .dataDir = data,
                              .umuRun = umu};
    const wine::Prepared umuRun = wine::prepare(proton, viaUmu);
    expect(umuRun.refusal.empty() && proton.launch.program == umu.string() &&
               proton.launch.args == std::vector<std::string>{exe.string()},
           "a Proton build starts the .exe through umu-run");
    expect(std::ranges::find(umuRun.environment, "PROTONPATH=" + build.string()) !=
                   umuRun.environment.end() &&
               std::ranges::find(umuRun.environment,
                                 "WINEPREFIX=" + (data / "wine-prefixes/own-7").string()) !=
                   umuRun.environment.end(),
           "with umu's environment and the game's own prefix");
}

/// One shortcut as Steam's binary KeyValues writes it.
std::string shortcut(const std::string& index, std::int32_t appId, const std::string& name,
                     const std::string& exe, const std::string& start, const std::string& options) {
    const auto text = [](const std::string& key, const std::string& value) {
        return std::string{"\x01"} + key + '\0' + value + '\0';
    };
    std::string out = std::string{"\x00", 1} + index + '\0';
    out += std::string{"\x02"} + "appid" + '\0';
    for (unsigned i = 0; i < 4; ++i) {
        out += static_cast<char>((static_cast<std::uint32_t>(appId) >> (8U * i)) & 0xFFU);
    }
    out += text("AppName", name) + text("Exe", exe) + text("StartDir", start) +
           text("LaunchOptions", options);
    out += std::string{"\x00", 1} + "tags" + '\0' + "\x08";
    return out + "\x08";
}

void steamShortcutsAreRead(const fs::path& dir) {
    const fs::path root = dir / "Steam";
    const std::string bytes =
        std::string{"\x00", 1} + "shortcuts" + '\0' +
        shortcut("0", -1395302980, "Eden", "\"/apps/eden.appimage\"", "\"/apps/\"", "") +
        shortcut("1", 12, "RE4", "\"/x/re4.sh\"", "\"/x/\"",
                 "PROTON_LOG=1 %command% -windowed \"two words\"") +
        "\x08\x08";
    fs::create_directories(root / "userdata/1/config");
    std::ofstream{root / "userdata/1/config/shortcuts.vdf", std::ios::binary} << bytes;
    const std::optional<opensu::vdf::Node> parsed = opensu::vdf::parseBinary(bytes);
    expect(parsed && parsed->str({"shortcuts", "1", "AppName"}) == "RE4", "binary KeyValues parse");
    expect(!opensu::vdf::parseBinary(std::string{"\x00", 1} + "open"),
           "a cut-off file does not parse");

    const std::vector<own::Entry> found = own::steamShortcuts({root, root});
    expect(found.size() == 2, "each shortcut once, however many roots name it");
    expect(found[0].title == "Eden" && found[0].file == "/apps/eden.appimage" &&
               found[0].workingDirectory == "/apps/" && found[0].originId == "2899664316" &&
               found[0].origin == own::Origin::SteamShortcut,
           "quotes dropped and the app id unsigned");
    expect(found[1].args == std::vector<std::string>{"-windowed", "two words"},
           "launch options after %command%, quoted words kept whole");
}

/// How each of `games` starts, by title.
std::string startsOf(const std::vector<Game>& games) {
    std::string starts;
    for (const Game& game : games) {
        starts += game.title + ": " + game.launch.program + " in " +
                  game.launch.workingDirectory.string() + ", prefix " + game.winePrefix.string() +
                  ", app " + game.artworkKey + ", " + game.unavailable;
        for (const std::vector<std::string>& words : {game.launch.args, game.launch.environment}) {
            for (const std::string& word : words) {
                starts += " [" + word + "]";
            }
        }
        starts += '\n';
    }
    return starts;
}

std::string textOf(const fs::path& file) {
    std::ifstream in{file};
    return {std::istreambuf_iterator<char>{in}, {}};
}

/// Lutris has Resident Evil 4 Remake (4) and Old Wine (6), whose files `<dir>/games` holds, and
/// Lies of P (2), whose file is not there.
void importsAreKeptWhole(const fs::path& dir, const opensu::library::lutris::Folders& lutris,
                         const fs::path& re4Exe) {
    const opensu::library::lutris::Folders gone{dir / "none", dir / "none"};
    const fs::path file = dir / "own-games.json";
    // As the records were when they kept only Lutris's id for a game, one with a file even so.
    const std::string before =
        R"({"next": 9, "games": [
{"id": "1", "title": "RE4", "file": "", "origin": "lutris", "originId": "4"},
{"id": "2", "title": "Lies of P", "file": "", "origin": "lutris", "originId": "2", "steamAppId": "999"},
{"id": "5", "title": "Lost", "file": "/old/lost.exe", "origin": "lutris", "originId": "77"}]})";
    std::ofstream{file} << before;
    const own::Records records{file};
    const auto list = [&](const opensu::library::lutris::Folders& from) {
        own::Provider provider{records, from, {dir / "games"}, {}, dir / "no-applications"};
        return provider.list(std::stop_token{});
    };

    const std::vector<Game> without = list(gone);
    expect(textOf(file) == before, "with no Lutris the records stay as they are");
    expect(without.size() == 5 && without[0].id == "own:1" && without[0].launch.empty() &&
               !without[0].unavailable.empty(),
           "and every entry is still listed, saying what is missing");

    const std::vector<Game> games = list(lutris);
    expect(games.size() == 4, "a found game that is an entry's is that entry");
    const Game& re4 = games[0];
    expect(re4.id == "own:1" && re4.title == "RE4",
           "a kept game loses its favourites and name when its id or title changes");
    expect(re4.winePrefix == "/pfx", "a kept game without its prefix starts with no saves");
    expect(re4.launch.program == re4Exe.string() &&
               re4.launch.args == std::vector<std::string>{"-dx12", "two words"} &&
               re4.launch.workingDirectory == "/games" &&
               re4.launch.environment == std::vector<std::string>{"A=1", "GAMEID=2050650",
                                                                  "LANG=fr",
                                                                  "WINEDLLOVERRIDES=winmm=n,b"},
           "one without its arguments, variables or DLL overrides starts unlike in Lutris");
    expect(re4.artworkKey == "2050650", "one without its Steam app shows another game's cover");
    expect(games[1].artworkKey == "999" && games[1].file == "/far/Lies/LOP.exe" &&
               games[1].unavailable.find("/far/Lies/LOP.exe") != std::string::npos,
           "its own match wins; a file not there now is kept and named");
    expect(games[2].id == "own:5" && games[2].launch.empty() &&
               games[2].unavailable.find("Lutris") != std::string::npos,
           "one Lutris no longer has is kept and says so");
    expect(games[3].fromGameFolder && games[3].launch.program.ends_with("old.exe") &&
               games[3].winePrefix == dir / "games/pfx",
           "a found game Lutris has starts in the prefix with its saves");

    const std::string kept = textOf(file);
    expect(startsOf(list(gone)) == startsOf(games) && textOf(file) == kept,
           "with Lutris gone the next listing starts every one the same, writing nothing");
    expect(records.setFile("5", re4Exe) && list(gone)[2].launch.program == re4Exe.string(),
           "picking its file starts the one whose start was not known");
    records.add(own::lutrisGames(lutris).value().at(1));
    expect(records.all().back().winePrefix == "/far/Lies" && !records.all().back().startUnknown,
           "an import is kept whole from the start");
}

/// My Little Universe on the Ally: Lutris had it, two folders down in the games folder.
void aDeepGameLutrisHadIsListed(const fs::path& dir) {
    const fs::path deep = dir / "games/My.Little.Universe.v1.5.1/game/My Little Universe.exe";
    const fs::path beside = dir / "games/Supraland/Supraland.exe";
    const fs::path launcher = dir / "games/Supraland/bin/launcher.exe";
    for (const fs::path& file : {deep, beside, launcher}) {
        fs::create_directories(file.parent_path());
        std::ofstream{file} << "MZ";
    }
    const fs::path file = dir / "own-games.json";
    const auto start = [](const char* title, const fs::path& program) {
        return R"({"id": "", "origin": "lutris", "originId": "1", "startKept": true, "title": ")" +
               std::string{title} + R"(", "winePrefix": "/pfx", "file": ")" + program.string() +
               "\"}";
    };
    std::ofstream{file} << R"({"next": 1, "games": [], "folderStarts": [)"
                        << start("My Little Universe", deep) << ","
                        << start("Supraland's launcher", launcher) << ","
                        << start("Gone", dir / "games/Gone/game/gone.exe") << "]}";
    own::Provider provider{own::Records{file},
                           {dir / "none", dir / "none"},
                           {dir / "games"},
                           {},
                           dir / "no-applications"};
    const std::vector<Game> games = provider.list(std::stop_token{});
    expect(games.size() == 2, "the deep game is listed, and a found game only once");
    const auto found = std::ranges::find(games, "My Little Universe", &Game::title);
    expect(found != games.end() && found->fromGameFolder && found->winePrefix == "/pfx" &&
               found->launch.program == deep.string(),
           "and starts in the prefix with its saves");
}

void lutrisConfigsAreRead(const fs::path& dir) {
    namespace lutris = opensu::library::lutris;
    const fs::path yaml = file(dir / "folded.yml",
                               "game:\n  exe: /g/Kirby and the\n    Forgotten: Land.exe\n"
                               "  args: \"Luigi\\u2019s \\\"M\\\"\\\n    \\ \\xE9\"\n"
                               "  prefix: 'it''s'\nsystem:\n  env:\n    A: ''\n    B: b\n",
                               false);
    expect(lutris::configValue(yaml, {"game", "exe"}) == "/g/Kirby and the Forgotten: Land.exe",
           "a long value is folded over lines");
    expect(lutris::configValue(yaml, {"game", "args"}) == "Luigi\xE2\x80\x99s \"M\" \xC3\xA9",
           "a double-quoted one has escapes, its folds too");
    expect(lutris::configValue(yaml, {"game", "prefix"}) == "it's", "a quote is written twice");
    expect(lutris::configMapping(yaml, {"system", "env"}) ==
               std::vector<std::pair<std::string, std::string>>{{"A", ""}, {"B", "b"}},
           "an empty value is a value");
}

void lutrisGamesAreRead(const fs::path& dir) {
    expect(!own::lutrisGames({dir / "none", dir / "none"}), "no Lutris is no games");
    // Newer Lutris keeps its YAML under the config home, its database under the data home.
    fs::create_directories(dir / "config/lutris/games");
    const opensu::library::lutris::Folders lutris =
        opensu::library::lutris::foldersOf(dir, dir / "config");
    expect(opensu::library::lutris::foldersOf(dir, dir / "none").config == dir / "lutris",
           "an older Lutris, with its YAML beside its database, offers its games");
    fs::create_directories(dir / "lutris");
    const fs::path db = dir / "lutris/pga.db";
    sqlite3* database = nullptr;
    expect(sqlite3_open(db.string().c_str(), &database) == SQLITE_OK, "a fake pga.db is made");
    expect(sqlite3_exec(database,
                        "CREATE TABLE games (id INTEGER PRIMARY KEY, name TEXT, installed INTEGER,"
                        "configpath TEXT, runner TEXT, service TEXT, service_id TEXT);"
                        "INSERT INTO games VALUES (2, 'Lies of P', 1, 'lies', 'wine', '', ''),"
                        "(3, 'Gone', 0, '', 'wine', '', ''),"
                        "(9, 'Elden Ring', 1, 'elden', 'steam', '', ''),"
                        "(4, 'Resident Evil 4 Remake', 1, 're4', 'wine', '', ''),"
                        "(5, 'Portal', 1, '', 'steam', 'steam', '400'),"
                        "(6, 'Old Wine', 1, 'pinned', 'wine', '', ''),"
                        "(7, 'Emulated', 1, 'shad', 'linux', '', '');",
                        nullptr, nullptr, nullptr) == SQLITE_OK,
           "the fake holds games");
    sqlite3_close(database);
    const fs::path re4Exe = dir / "games/Resident Evil 4/re4.exe";
    fs::create_directories(re4Exe.parent_path());
    std::ofstream{re4Exe} << "MZ";
    const fs::path oldExe = dir / "games/Old Wine/old.exe";
    fs::create_directories(oldExe.parent_path());
    std::ofstream{oldExe} << "MZ";
    std::ofstream{dir / "config/lutris/games/re4.yml"}
        << "game:\n  args: -dx12 'two words'\n  exe: " << re4Exe.string()
        << "\n"
           "  prefix: /pfx\n  working_dir: /games\nsystem:\n  env:\n"
           "    GAMEID: '2050650'\nwine:\n  overrides:\n    winmm: n, b\n";
    std::ofstream{dir / "config/lutris/games/lies.yml"}
        << "game:\n  exe: LOP.exe\n  prefix: /far/Lies\nsystem:\n  env:\n"
           "    GAMEID: umu-1627720\n    LANG: de\n";
    std::ofstream{dir / "config/lutris/system.yml"}
        << "system:\n  env:\n    LANG: fr\n    A: '1'\n";
    std::ofstream{dir / "config/lutris/games/elden.yml"} << "game:\n  appid: 1245620\n";
    std::ofstream{dir / "config/lutris/games/pinned.yml"} << "game:\n  exe: " << oldExe.string()
                                                          << "\nwine:\n  version: lutris-7.2\n";
    fs::create_directories(dir / "games/pfx/drive_c");
    std::ofstream{dir / "games/pfx/user.reg"} << "";
    const fs::path appImage = dir / "tool.AppImage";
    std::ofstream{appImage} << "#!/bin/sh\n";
    fs::permissions(appImage, fs::perms::owner_all);
    std::ofstream{dir / "config/lutris/games/shad.yml"}
        << "game:\n  args: -d\n  exe: " << appImage.string() << "\n";
    const auto before = fs::last_write_time(db);
    const std::vector<own::Entry> found = own::lutrisGames(lutris).value();
    std::vector<std::string> offered;
    offered.reserve(found.size());
    for (const own::Entry& entry : found) {
        offered.push_back(entry.title);
    }
    expect(offered == std::vector<std::string>{"Emulated", "Lies of P", "Old Wine",
                                               "Resident Evil 4 Remake"},
           "Add a game offers only what openSU can start: not Steam's games, not removed ones");
    expect(fs::last_write_time(db) == before && !fs::exists(dir / "lutris/pga.db-journal") &&
               !fs::exists(dir / "lutris/pga.db-shm"),
           "Lutris's database is only read");

    // Lutris and the folder scan that finds its Windows games are Linux's.
    if (folder::thisHost() != folder::Host::Linux) {
        return;
    }
    importsAreKeptWhole(dir, lutris, re4Exe);
}

void aShortcutStartsAsItSaysNow(const fs::path& dir) {
    const fs::path shortcut = file(dir / "astro.desktop",
                                   "[Desktop Entry]\nType=Application\nName=Astro\n"
                                   "Exec=old-launcher run\n",
                                   false);
    std::string refused;
    const own::Records records{dir / "own-games.json"};
    records.add(own::pickedEntry(shortcut, refused).value());
    file(shortcut,
         "[Desktop Entry]\nType=Application\nName=Astro\nPath=/g/astro\n"
         "Exec=new-launcher play\n",
         false);
    own::Provider provider{records, {}, {}, {}, dir / "no-applications"};
    const std::vector<Game> games = provider.list(std::stop_token{});
    expect(games.size() == 1 && games[0].launch.program == "new-launcher" &&
               games[0].launch.args == std::vector<std::string>{"play"} &&
               games[0].launch.workingDirectory == "/g/astro",
           "an entry added from a shortcut starts as the shortcut says now");
    expect(games[0].title == "Astro" && records.all()[0].command[0] == "old-launcher",
           "its record is left as added");
}

void shortcutsSharingAProgramAreEachListed(const fs::path& dir) {
    // Only Linux's folder scan reads `.desktop` shortcuts.
    if (folder::thisHost() != folder::Host::Linux) {
        return;
    }
    file(dir / "games/z3d.desktop",
         "[Desktop Entry]\nType=Application\nName=Zelda 3D\nExec=/bin/uv run z3d\n", false);
    file(dir / "games/xmen.desktop",
         "[Desktop Entry]\nType=Application\nName=X-Men 2\nExec=/bin/uv run xmen\n", false);
    const own::Records records{dir / "own-games.json"};
    const opensu::library::lutris::Folders lutris =
        opensu::library::lutris::foldersOf(dir / "none", dir / "none");
    own::Provider provider{records, lutris, {dir / "games"}, {}, dir / "no-applications"};
    const std::vector<Game> games = provider.list(std::stop_token{});
    expect(games.size() == 2, "shortcuts that run one interpreter are each a game");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "own-games"};
    recordsKeepEntries(scratch.path() / "records");
    filesAreKnownAndTitled(scratch.path() / "files");
    launchesFollowTheKind(scratch.path() / "launch");
    windowsRunsInItsOwnPrefix(scratch.path() / "windows");
    steamShortcutsAreRead(scratch.path() / "shortcuts");
    if (folder::thisHost() == folder::Host::Linux) {
        aDeepGameLutrisHadIsListed(scratch.path() / "deep");
    }
    lutrisConfigsAreRead(scratch.path() / "lutris-config");
    lutrisGamesAreRead(scratch.path() / "lutris");
    aShortcutStartsAsItSaysNow(scratch.path() / "shortcut-now");
    shortcutsSharingAProgramAreEachListed(scratch.path() / "shared-program");
    std::printf("own_games: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
