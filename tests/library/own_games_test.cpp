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
#include <optional>
#include <string>
#include <string_view>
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

    const Game lutris = own::gameOf(
        {.id = "5", .title = "L", .file = {}, .origin = own::Origin::Lutris, .originId = "7"});
    expect(lutris.launch.program == "lutris" &&
               lutris.launch.args == std::vector<std::string>{"lutris:rungameid/7"},
           "a Lutris game runs through Lutris");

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

void lutrisGamesAreRead(const fs::path& dir) {
    expect(own::lutrisGames({dir / "none", dir / "none"}).empty(), "no Lutris is no games");
    // Newer Lutris keeps its YAML under the config home, its database under the data home.
    fs::create_directories(dir / "config/lutris/games");
    const opensu::library::lutris::Folders lutris =
        opensu::library::lutris::foldersOf(dir, dir / "config");
    expect(lutris.data == dir / "lutris" && lutris.config == dir / "config/lutris",
           "Lutris's YAML is read from its config folder once there is one");
    expect(opensu::library::lutris::foldersOf(dir, dir / "none").config == dir / "lutris",
           "else from its data folder");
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
        << "system:\n  env:\n    GAMEID: umu-1627720\n";
    std::ofstream{dir / "config/lutris/games/elden.yml"} << "game:\n  appid: 1245620\n";
    std::ofstream{dir / "config/lutris/games/pinned.yml"}
        << "game:\n  exe: " << oldExe.string()
        << "\n  prefix: /pfx\nwine:\n  version: lutris-7.2\n";
    const fs::path appImage = dir / "tool.AppImage";
    std::ofstream{appImage} << "#!/bin/sh\n";
    fs::permissions(appImage, fs::perms::owner_all);
    std::ofstream{dir / "config/lutris/games/shad.yml"}
        << "game:\n  args: -d\n  exe: " << appImage.string() << "\n";
    const auto before = fs::last_write_time(db);
    const std::vector<own::Entry> found = own::lutrisGames(lutris);
    expect(found.size() == 6 && found[0].title == "Elden Ring" && found[0].originId == "9" &&
               found[2].title == "Lies of P" && found[0].origin == own::Origin::Lutris,
           "installed games by name");
    const auto named = [&found](std::string_view title) {
        return *std::ranges::find(found, title, &own::Entry::title);
    };
    const own::Entry re4 = named("Resident Evil 4 Remake");
    expect(re4.file == re4Exe && re4.winePrefix == "/pfx" && re4.workingDirectory == "/games" &&
               re4.args == std::vector<std::string>{"-dx12", "two words"},
           "a game on Lutris's GE-Proton starts from its config");
    expect(re4.environment ==
               std::vector<std::string>{"GAMEID=2050650", "WINEDLLOVERRIDES=winmm=n,b"},
           "its environment and DLL overrides come with it");
    expect(named("Old Wine").file.empty(), "a game on a Wine build of its own stays with Lutris");
    expect(named("Lies of P").file.empty(), "a game with no program stays with Lutris");
    expect(named("Elden Ring").file.empty(), "a Steam game stays with Lutris");
    expect(named("Emulated").file == appImage && named("Emulated").winePrefix.empty(),
           "a Linux game starts from its config");
    expect(re4.title == "Resident Evil 4 Remake" && re4.steamAppId == "2050650",
           "a Wine game is the Steam app umu runs it as");
    expect(re4.lutrisProgram == "re4.exe", "a game's program is its exe's file name");
    expect(named("Lies of P").steamAppId == "1627720", "umu's umu- prefix is dropped");
    expect(found[0].steamAppId == "1245620", "a Steam runner's game is its appid");
    expect(named("Portal").steamAppId == "400",
           "a game from Lutris's Steam service is its service id");
    expect(fs::last_write_time(db) == before && !fs::exists(dir / "lutris/pga.db-journal") &&
               !fs::exists(dir / "lutris/pga.db-shm"),
           "Lutris's database is only read");

    // Lutris and the folder scan that finds its Windows games are Linux's.
    if (folder::thisHost() != folder::Host::Linux) {
        return;
    }
    const own::Records records{dir / "own-games.json"};
    records.add({.id = {},
                 .title = "Resident Evil 4 Remake",
                 .origin = own::Origin::Lutris,
                 .originId = "4"});
    records.add({.id = {},
                 .title = "Lies of P",
                 .origin = own::Origin::Lutris,
                 .originId = "2",
                 .steamAppId = "999"});
    own::Provider provider{records, lutris, {dir / "games"}, {}, dir / "no-applications"};
    const std::vector<Game> games = provider.list(std::stop_token{});
    expect(games.size() == 3, "a found game Lutris runs as an entry is that entry");
    expect(games[2].fromGameFolder && games[2].fromLutris && games[2].launch.program == "lutris" &&
               games[2].launch.args == std::vector<std::string>{"lutris:rungameid/6"} &&
               games[2].processHint == "old.exe",
           "a found game Lutris runs runs as Lutris runs it");
    expect(games[0].artworkKey == "2050650",
           "an entry imported without its Steam app takes the one Lutris names");
    expect(games[1].artworkKey == "999", "the entry's own match wins over Lutris's");
    expect(games[0].launch.program == re4Exe.string() && games[0].fromLutris &&
               games[0].winePrefix == "/pfx" && games[0].launch.environment.size() == 2,
           "a listed Lutris game takes how it starts from Lutris");
    expect(games[1].launch.program == "lutris", "one Lutris's config cannot say stays with Lutris");
    expect(games[0].processHint == "re4.exe", "a Lutris game is watched by its program");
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
    lutrisGamesAreRead(scratch.path() / "lutris");
    aShortcutStartsAsItSaysNow(scratch.path() / "shortcut-now");
    shortcutsSharingAProgramAreEachListed(scratch.path() / "shared-program");
    std::printf("own_games: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
