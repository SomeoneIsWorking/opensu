// The Wine runner and prefix of Windows GOG and Epic launches, against a fake PATH and fake Steam
// folders under the test scratch: what is found, the shared and own prefixes, the arguments added,
// the GAMEID a Proton launch gets from the umu database, and the refusals.
#include "library/wine.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "launch/child_process.hpp"
#include "library/android_wine.hpp"
#include "library/ge_proton.hpp"
#include "library/umu_database.hpp"
#include "lucent/wine_prefix.h"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::library::Game;
using opensu::library::LaunchSpec;
using opensu::library::Source;
namespace wine = opensu::library::wine;
namespace umu = opensu::library::umu;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

fs::path binary(const fs::path& path) {
    fs::create_directories(path.parent_path());
    std::ofstream{path} << "#!/bin/sh\nexit 0\n";
    fs::permissions(path, fs::perms::owner_all);
    return path;
}

std::string textOf(const fs::path& path) {
    std::ifstream in{path, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
}

Game windowsGame(Source source, const std::string& id) {
    Game game;
    game.source = source;
    game.sourceId = id;
    game.id = std::string{source == Source::Gog ? "gog:" : "epic:"} + id;
    game.title = "Game " + id;
    game.installed = true;
    game.windowsInstall = true;
    game.launch = LaunchSpec{.program = source == Source::Gog ? "gogdl" : "legendary",
                             .args = {"launch", id}};
    return game;
}

void runnersAreFound(const fs::path& dir) {
    const fs::path bin = dir / "bin";
    const fs::path system = binary(bin / "wine");
    const fs::path root = dir / "steam";
    const fs::path ge = binary(root / "compatibilitytools.d/GE-Proton9-20/files/bin/wine");
    binary(root / "compatibilitytools.d/Broken/proton");
    const fs::path library = dir / "library";
    const fs::path old = binary(library / "steamapps/common/Proton 7.0/dist/bin/wine");
    const fs::path current = binary(library / "steamapps/common/Proton 9.0 (Beta)/files/bin/wine");
    binary(library / "steamapps/common/Other Game/files/bin/wine");
    const fs::path lutris = dir / "lutris";
    const fs::path lutrisWine = binary(lutris / "runners/wine/wine-ge-8-26-x86_64/bin/wine");

    const std::vector<wine::Runner> found =
        wine::discover(wine::Search{.executablePath = {bin},
                                    .steamRoots = {root},
                                    .steamLibraries = {library},
                                    .lutrisBuilds = lutris / "runners/wine"});
    const auto steam = [](const char* name, const fs::path& wine,
                          wine::Origin origin = wine::Origin::Steam) {
        // No `proton` script in these fakes: each is taken as its plain Wine.
        return wine::Runner{.name = name, .wine = wine, .proton = {}, .origin = origin};
    };
    expect(found == std::vector<wine::Runner>{steam("GE-Proton9-20", ge, wine::Origin::SteamTools),
                                              steam("Proton 9.0 (Beta)", current),
                                              steam("Proton 7.0", old),
                                              {.name = "wine-ge-8-26-x86_64",
                                               .wine = lutrisWine,
                                               .origin = wine::Origin::Lutris},
                                              {.name = "System Wine", .wine = system}},
           "Steam's Proton builds newest first, those added to its tools folder told apart, "
           "Lutris's Wine builds, then system Wine");
    const fs::path runners = dir / "runners";
    const fs::path mac = binary(runners / "GE-Proton11-12-macos-x86_64/bin/wine");
    const std::vector<wine::Runner> ours = wine::discover(wine::Search{.managed = runners});
    expect(ours == std::vector<wine::Runner>{{.name = "GE-Proton11-12-macos-x86_64",
                                              .wine = mac,
                                              .origin = wine::Origin::OpenSU}},
           "a plain Wine build in " OPENSU_DISPLAY_NAME "'s runners folder is " OPENSU_DISPLAY_NAME
           "'s, run as plain Wine");
    const fs::path older = binary(runners / "GE-Proton11-12-macos-4/bin/wine");
    const fs::path newer = binary(runners / "GE-Proton11-12-macos-5/bin/wine");
    expect(
        wine::discover(wine::Search{.managed = runners}) ==
            std::vector<wine::Runner>{
                {.name = "GE-Proton11-12-macos-5", .wine = newer, .origin = wine::Origin::OpenSU},
                {.name = "GE-Proton11-12-macos-4", .wine = older, .origin = wine::Origin::OpenSU},
                {.name = "GE-Proton11-12-macos-x86_64",
                 .wine = mac,
                 .origin = wine::Origin::OpenSU}},
        "downloaded macOS builds come first, newest revision first, and run as plain Wine");
    expect(wine::discover(wine::Search{}).empty(), "nothing searched finds nothing");
    expect(wine::discover(wine::Search{.executablePath = {},
                                       .steamRoots = {root, root},
                                       .steamLibraries = {library, library}})
                   .size() == 3,
           "a folder searched twice lists each runner once");
}

void automaticTakesTheFirstThatRuns(const fs::path& dir) {
    const wine::Runner ours{.name = "GE-Proton11-11",
                            .wine = dir / "ours/files/bin/wine",
                            .proton = dir / "ours",
                            .origin = wine::Origin::OpenSU};
    const wine::Runner steam{.name = "Proton 9.0",
                             .wine = dir / "steam/files/bin/wine",
                             .proton = dir / "steam",
                             .origin = wine::Origin::Steam};
    const wine::Runner lutris{
        .name = "wine-ge-8-26", .wine = dir / "lutris/bin/wine", .origin = wine::Origin::Lutris};
    const wine::Runner system{.name = "System Wine", .wine = dir / "bin/wine"};
    wine::Choice choice{.runner = {},
                        .pins = {},
                        .found = {ours, steam, lutris, system},
                        .dataDir = dir,
                        .own = {},
                        .umuRun = dir / "umu-run"};
    const auto reason = [&choice]() {
        return wine::resolve(choice, "gog:1")->reason;
    };
    expect(reason() == wine::Reason::OpenSUGeProton, OPENSU_DISPLAY_NAME "'s GE-Proton first");
    choice.found = {steam, lutris, system};
    expect(reason() == wine::Reason::SteamProton && wine::runnerOf(choice, "gog:1") == steam,
           "no GE-Proton: Steam's Proton");
    wine::Runner added = steam;
    added.origin = wine::Origin::SteamTools;
    choice.found = {added, lutris, system};
    expect(reason() == wine::Reason::SteamProton && wine::runnerOf(choice, "gog:1") == added,
           "a build added to Steam's tools folder is Steam's Proton too");
    choice.found = {lutris, system};
    expect(reason() == wine::Reason::SystemWine, "neither: system Wine, never a build of Lutris's");
    choice.found = {ours, steam, system};
    choice.umuRun.clear();
    expect(reason() == wine::Reason::SystemWine, "a Proton build needs a umu-run");
    choice.pins = {{"gog:1", steam.wine}};
    expect(reason() == wine::Reason::Pinned && wine::runnerOf(choice, "gog:1") == steam,
           "a pin wins over Automatic");
    choice.found.clear();
    expect(!wine::resolve(choice, "gog:2"), "nothing found: nothing");
}

void prefixesAreReadiedForTheRunner(const fs::path& dir) {
    const wine::Runner proton{.name = "GE-Proton11-11",
                              .wine = dir / "ge/files/bin/wine",
                              .proton = dir / "ge",
                              .origin = wine::Origin::OpenSU};
    const wine::Runner plain{.name = "System Wine", .wine = dir / "bin/wine"};
    const fs::path prefix = dir / "wine-prefix";
    expect(wine::readyPrefix(prefix, proton).prefix == prefix && fs::is_directory(prefix) &&
               !fs::exists(dir / "wine-prefix.system-wine-saves"),
           "a new prefix is made, with nothing to keep");
    const std::string me = lucent::wine_prefix::login();
    expect(fs::is_directory(prefix / "drive_c/users" / me / "Documents") &&
               !fs::is_symlink(prefix / "drive_c/users/steamuser/Documents"),
           "with the user's folders in it, under the name either Wine gives the user");
    std::ofstream{prefix / "drive_c/users" / me / "save.dat"} << "1";
    std::ofstream{prefix / "system.reg"} << "WINE REGISTRY Version 2\n";
    expect(wine::readyPrefix(prefix, plain).prefix == prefix &&
               !fs::exists(dir / "wine-prefix.plain-wine"),
           "plain Wine runs in a prefix plain Wine made");
    const wine::ReadyPrefix toProton = wine::readyPrefix(prefix, proton);
    expect(toProton.refusal.empty() && toProton.prefix == prefix &&
               fs::exists(dir / "wine-prefix.system-wine-saves/drive_c/users/steamuser/save.dat") &&
               fs::exists(dir / "wine-prefix.system-wine-saves/system.reg"),
           "Proton runs in it too, its saves copied first");
    fs::create_directory_symlink(".", prefix / "pfx");
    const wine::ReadyPrefix toWine = wine::readyPrefix(prefix, plain);
    expect(toWine.refusal.empty() && toWine.prefix == dir / "wine-prefix.plain-wine" &&
               fs::exists(dir / "wine-prefix.plain-wine/drive_c/users/steamuser/save.dat") &&
               fs::is_symlink(dir / "wine-prefix.plain-wine/drive_c/users" / me) &&
               !fs::exists(dir / "wine-prefix.plain-wine/system.reg"),
           "plain Wine never runs in a Proton prefix: it gets its own, starting from its saves");
    std::ofstream{prefix / "drive_c/users/steamuser/save.dat"} << "2";
    static_cast<void>(wine::readyPrefix(prefix, plain));
    std::ifstream kept{dir / "wine-prefix.plain-wine/drive_c/users/steamuser/save.dat"};
    std::string line;
    std::getline(kept, line);
    expect(line == "1", "and copies them only the first time");
}

/// The start of a PE file for `machine`, as Wine's kernel32 has it.
void systemFile(const fs::path& file, unsigned machine) {
    std::string bytes(0x40, '\0');
    bytes[0x3c] = 0x40;
    bytes += std::string("PE\0\0", 4);
    bytes += static_cast<char>(machine & 0xff);
    bytes += static_cast<char>(machine >> 8);
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << bytes;
}

/// A Mac's Rosetta build and its arm64 Wine, which cannot open each other's prefixes.
void savesFollowAMacsRunner(const fs::path& dir) {
    constexpr unsigned x64 = 0x8664;
    constexpr unsigned arm64 = 0xaa64;
    const wine::Runner rosetta{.name = "GE-Proton11-12-macos-14",
                               .wine = binary(dir / "rosetta/bin/wine")};
    const wine::Runner arm{.name = "wine-arm64-df571d4-fex-829c048",
                           .wine = binary(dir / "arm/bin/wine")};
    systemFile(dir / "rosetta/lib/wine/x86_64-windows/kernel32.dll", x64);
    systemFile(dir / "arm/lib/wine/aarch64-windows/kernel32.dll", arm64);
    const fs::path prefix = dir / "wine-prefix";
    expect(wine::readyPrefix(prefix, rosetta).prefix == prefix, "a new prefix serves any Wine");
    systemFile(prefix / "drive_c/windows/system32/kernel32.dll", x64);
    std::ofstream{prefix / "drive_c/users/steamuser/Documents/a.sav"} << "from Rosetta";
    std::ofstream{prefix / "user.reg"} << "WINE REGISTRY Version 2\n\n[Software\\\\Studio] 100\n"
                                          "\"level\"=\"7\"\n\n";

    const wine::ReadyPrefix ready = wine::readyPrefix(prefix, arm);
    const std::string me = lucent::wine_prefix::login();
    expect(ready.refusal.empty() && ready.prefix == dir / "wine-prefix-arm64" &&
               wine::prefixUnder(prefix, arm) == ready.prefix,
           "the arm64 Wine gets a prefix of its own beside the Rosetta build's");
    expect(textOf(ready.prefix / "drive_c/users" / me / "Documents/a.sav") == "from Rosetta" &&
               textOf(ready.prefix / "user.reg").find("\"7\"") != std::string::npos,
           "with the player's saves and the games' settings");
    std::ofstream{ready.prefix / "drive_c/users" / me / "Documents/b.sav"} << "from arm64";
    expect(wine::readyPrefix(prefix, rosetta).prefix == prefix &&
               textOf(prefix / "drive_c/users/steamuser/Documents/b.sav") == "from arm64",
           "and back on the Rosetta build, the saves made since are there");
}

void prefixesAreSharedUnlessOwn(const fs::path& dir) {
    const fs::path data = dir / "data";
    wine::OwnPrefixes own;
    const Game gog = windowsGame(Source::Gog, "1207658930");
    const Game epic = windowsGame(Source::Epic, "Sugar/../Free");
    expect(wine::prefixFor(data, gog, own) == data / "wine-prefix", "by default one shared prefix");
    own.set(gog.id, true);
    expect(wine::prefixFor(data, gog, own) == data / "wine-prefixes/gog-1207658930",
           "a game set to its own gets <store>-<id>");
    expect(wine::prefixFor(data, epic, own) == data / "wine-prefix", "others still share");
    expect(wine::ownPrefix(data, epic) == data / "wine-prefixes/epic-Sugar_.._Free",
           "an id cannot leave the prefixes folder");
    own.set(gog.id, false);
    expect(!own.contains(gog.id), "set back to shared");
    Game kept = windowsGame(Source::Own, "4");
    kept.winePrefix = dir / "lutris-prefix";
    expect(wine::prefixFor(data, kept, own) == kept.winePrefix,
           "a game another launcher keeps in a prefix stays there");
}

void plainWineIsStoppedAndAsksForNothing(const fs::path& dir) {
    const fs::path data = dir / "data";
    const fs::path bare = binary(dir / "bare/bin/wine");
    const fs::path server = binary(dir / "bare/bin/wineserver");
    wine::Choice choice{.runner = bare, .found = {{"Bare", bare}}, .dataDir = data};
    Game gog = windowsGame(Source::Gog, "2");
    const wine::Prepared prepared = wine::prepare(gog, choice);
    expect(prepared.environment == std::vector<std::string>{"WINEDLLOVERRIDES=mscoree,mshtml="},
           "a Wine without Mono or Gecko is kept from asking to install them");
    expect(
        gog.launch.shared && gog.launch.shared->key == (data / "wine-prefix").string() &&
            gog.launch.shared->start ==
                std::vector<std::string>{
                    "/bin/sh", "-c",
                    R"("$0" -p && "$1" wineboot && { sleep infinity | "$1" cmd /k >/dev/null 2>&1 & })",
                    server.string(), bare.string()} &&
            gog.launch.shared->stop == std::vector<std::string>{server.string(), "-k"} &&
            gog.launch.shared->environment ==
                std::vector<std::string>{"WINEPREFIX=" + (data / "wine-prefix").string(),
                                         "WINEDLLOVERRIDES=mscoree,mshtml="},
        "its prefix's wineserver and services run beside the games, ended after the last");

    const fs::path full = binary(dir / "full/bin/wine");
    fs::create_directories(dir / "full/share/wine/mono");
    fs::create_directories(dir / "full/share/wine/gecko");
    choice.runner = full;
    choice.found = {{"Full", full}};
    Game epic = windowsGame(Source::Epic, "Owned");
    expect(wine::prepare(epic, choice).environment.empty() && !epic.launch.shared,
           "a Wine with both is left to them, and one with no wineserver beside it to its group");
}

void launchesGetTheRunnerAndPrefix(const fs::path& dir) {
    const fs::path data = dir / "data";
    const fs::path runner = binary(dir / "runners/wine");
    wine::Choice choice{.runner = runner,
                        .found = {{"System Wine", runner}},
                        .dataDir = data,
                        .own = wine::OwnPrefixes{{"epic:Fortnite"}}};

    Game gog = windowsGame(Source::Gog, "2");
    expect(wine::prepare(gog, choice).refusal.empty(), "a Windows GOG install is prepared");
    expect(gog.launch.args == std::vector<std::string>{"launch", "2", "--wine", runner.string(),
                                                       "--wine-prefix",
                                                       (data / "wine-prefix").string()},
           "gogdl gets the picked plain Wine and the shared prefix");
    expect(fs::is_directory(data / "wine-prefix"), "the shared prefix folder is made");

    Game epic = windowsGame(Source::Epic, "Fortnite");
    expect(wine::prepare(epic, choice).refusal.empty(), "a Windows Epic install is prepared");
    expect(epic.launch.args ==
               std::vector<std::string>{"launch", "Fortnite", "--wine", runner.string(),
                                        "--wine-prefix",
                                        (data / "wine-prefixes/epic-Fortnite").string()},
           "legendary gets --wine and the game's own prefix");

    static constexpr opensu::library::SourceInfo madeUp{
        .key = "plugin-made-up", .label = "Made up", .plugin = true};
    Game asked = windowsGame(Source{madeUp}, "7");
    asked.launch = LaunchSpec{.program = {}, .args = {"-mine"}};
    asked.launch.ask = [](const std::function<bool()>&) {
        return opensu::library::AskedCommand{.program = "/games/7/game.exe"};
    };
    expect(wine::prepare(asked, choice).refusal.empty() &&
               asked.launch.askedUnder == std::vector<std::string>{runner.string()} &&
               asked.launch.args == std::vector<std::string>{"-mine"},
           "what a plugin names is started with the runner");

    Game linux = windowsGame(Source::Gog, "3");
    linux.windowsInstall = false;
    Game steam = windowsGame(Source::Steam, "10");
    steam.launch = LaunchSpec{.program = "steam", .args = {"-applaunch", "10"}};
    expect(wine::prepare(linux, choice).refusal.empty() &&
               linux.launch.args == std::vector<std::string>{"launch", "3"},
           "a Linux install is left as it is");
    expect(wine::prepare(steam, choice).refusal.empty() &&
               steam.launch.args == std::vector<std::string>{"-applaunch", "10"},
           "a Steam game is left to Steam");
    Game fumarole = windowsGame(Source::Steam, "357300");
    fumarole.fromFumarole = true;
    fumarole.launch = LaunchSpec{.program = "fumarole", .args = {"launch", "357300"}};
    expect(wine::prepare(fumarole, choice).refusal.empty() &&
               fumarole.launch.args ==
                   std::vector<std::string>{"launch", "357300", "--wine", runner.string()},
           "fumarole gets the runner's Wine and keeps its own prefix");
    expect(fumarole.launch.shared &&
               fumarole.launch.shared->start ==
                   std::vector<std::string>{"fumarole", "prefix", "start", "357300", "--os",
                                            "windows", "--wine", runner.string()} &&
               fumarole.launch.shared->stop ==
                   std::vector<std::string>{"fumarole", "prefix", "stop", "357300", "--os",
                                            "windows", "--wine", runner.string()} &&
               fumarole.launch.shared->key == choice.fumarolePrefix.string(),
           "fumarole's prefix keeps its Wine session beside its games, under the same runner");

    const fs::path picked = binary(dir / "runners/proton-wine");
    choice.runner = picked;
    Game chosen = windowsGame(Source::Gog, "4");
    expect(wine::prepare(chosen, choice).refusal.empty() &&
               chosen.launch.args[3] == picked.string(),
           "the player's runner wins over the first found");

    choice.runner = dir / "runners/gone";
    Game gone = windowsGame(Source::Gog, "5");
    const wine::Prepared missingPick = wine::prepare(gone, choice);
    expect(!missingPick.noRunner, "a missing pick is not the same as no runner at all");
    expect(missingPick.refusal ==
                   "The runner picked for Game 5 is no longer installed; pick another in "
                   "Settings › Runners › Wine" &&
               gone.launch.args.size() == 2,
           "a missing runner refuses the launch and leaves it untouched");

    choice.runner.clear();
    choice.found.clear();
    Game none = windowsGame(Source::Epic, "Owned");
    const wine::Prepared nothing = wine::prepare(none, choice);
    expect(nothing.noRunner &&
               nothing.refusal == "Game Owned cannot start: no Wine or Proton is installed",
           "nothing Automatic can run refuses the launch, as no runner at all");
}

} // namespace

void macRevisionsAreVersions() {
    using opensu::library::ge_proton::Version;
    using opensu::library::ge_proton::versionOf;
    expect(versionOf("GE-Proton11-12-macos-5") == Version{.major = 11, .minor = 12, .revision = 5},
           "a macOS release's revision is part of its version");
    expect(versionOf("GE-Proton11-12-macos-5") > versionOf("GE-Proton11-12-macos-4") &&
               versionOf("GE-Proton11-12-macos-4") > versionOf("GE-Proton11-11-macos-9"),
           "revisions order within a GE-Proton version");
    expect(versionOf("GE-Proton11-12") == Version{.major = 11, .minor = 12},
           "GE-Proton's own builds have none");
    expect(!versionOf("GE-Proton11-12-macos-x86_64") && !versionOf("GE-Proton11-12-macos-"),
           "a tarball's folder name is no release");
}

void aMacHasTwoLinesOfWine(const fs::path& dir) {
    namespace ge = opensu::library::ge_proton;
    expect(ge::macVersionOf("25.4.0") == ge::MacVersion{.major = 26, .minor = 4} &&
               ge::macVersionOf("24.6.0") == ge::MacVersion{.major = 15, .minor = 6} &&
               !ge::macVersionOf("generic"),
           "the macOS is told by its kernel's version");
    expect(ge::arm64Refusal({.major = 26, .minor = 4}).empty() &&
               ge::arm64Refusal({.major = 27, .minor = 0}).empty() &&
               ge::arm64Refusal({.major = 15, .minor = 6}) ==
                   "The arm64 Wine needs macOS 26.4 or later, and this Mac has 15.6",
           "an older Mac is told what the arm64 Wine needs");

    const fs::path runners = dir / "runners";
    const auto place = [&runners](const std::string& name, const std::string& published) {
        const fs::path wine = binary(runners / name / "bin/wine");
        std::string error;
        expect(published.empty() || ge::notePublished(runners / name, published, error),
               "a build is put there");
        return wine;
    };
    const fs::path placed = place("wine-arm64-1a76d2f-fex-abc1333", "");
    const fs::path older = place("wine-arm64-ffffff0-fex-1111111", "2026-12-25T10:37:01Z");
    const fs::path middle = place("wine-arm64-aaaaaa0-fex-1111111", "2026-12-25T12:29:16Z");
    const fs::path newest = place("wine-arm64-0000001-fex-1111111", "2026-12-25T19:02:44Z");
    binary(runners / "wine-arm64-53d7a28" / "bin/wine");
    const std::vector<ge::Build> builds = ge::ofLine(ge::installed(runners), ge::Line::MacArm64);
    expect(builds.size() == 4 && builds[0].wine == newest && builds[1].wine == middle &&
               builds[2].wine == older && builds[3].wine == placed,
           "arm64 builds go by when they were published, one unpacked by hand last");
    expect(ge::placedByHand(runners, placed) && !ge::placedByHand(runners, newest),
           "one unpacked by hand is told by the missing note");
    const std::vector<ge::Build> removed = ge::rotation(builds, {builds[2].dir});
    expect(removed.size() == 1 && removed[0].wine == placed,
           "a rotation leaves the newest two of the line and the one in use");
    expect(ge::buildOf(runners, newest) == newest.parent_path().parent_path() &&
               ge::buildOf(runners, dir / "elsewhere/bin/wine").empty(),
           "a build is told by the Wine in it");
}

void namesReadAsWords() {
    expect(wine::displayName("wine-arm64-1f91ea0-fex-829c048-dxmt-69135d6") ==
               "Wine arm64 1f91ea0-829c048-69135d6",
           "an arm64 build that names its DXMT shows that commit too");
    expect(wine::displayName("wine-arm64-df571d4-fex-829c048") == "Wine arm64 df571d4-829c048",
           "an arm64 Wine is named for its commits");
    expect(wine::displayName("GE-Proton11-5-x86_64") == "GE-Proton 11-5", "CPU suffix dropped");
    expect(wine::displayName("GE-Proton11-11") == "GE-Proton 11-11", "a space before the version");
    expect(wine::displayName("Proton 9.0 (Beta)") == "Proton 9.0 Beta", "no parentheses");
    expect(wine::displayName("wine-ge-8-26-x86_64") == "wine-ge 8-26", "a Lutris build");
    expect(wine::displayName("System Wine") == "System Wine" &&
               wine::displayName("Proton Experimental") == "Proton Experimental",
           "names without a version stay");
}

/// The environment value `name` in `environment`, or empty.
std::string valueOf(const std::vector<std::string>& environment, const std::string& name) {
    for (const std::string& pair : environment) {
        if (pair.starts_with(name + "=")) {
            return pair.substr(name.size() + 1);
        }
    }
    return {};
}

void protonLaunchesGetTheirUmuId(const fs::path& dir) {
    const fs::path proton = dir / "GE-Proton11-11";
    binary(proton / "files/bin/wine");
    const umu::Database database = umu::Database::parse(R"([
        {"title": "Age of Wonders", "umu_id": "umu-61500", "codename": "1207658883", "store": "gog"},
        {"title": "Borderlands 3", "umu_id": "umu-397540", "codename": "Catnip", "store": "egs"},
        {"title": "Dark and Darker", "umu_id": "umu-2016590", "codename": "none", "store": "none"}
    ])");
    expect(database.size() == 2, "a standalone entry has no store id to match");
    wine::Choice choice{.runner = {},
                        .found = {{.name = "GE-Proton11-11",
                                   .wine = proton / "files/bin/wine",
                                   .proton = proton,
                                   .origin = wine::Origin::OpenSU}},
                        .dataDir = dir / "data",
                        .umuRun = binary(dir / "umu-run"),
                        .umu = &database};
    const auto gameIdOf = [&choice](Game game) {
        const wine::Prepared prepared = wine::prepare(game, choice);
        expect(prepared.refusal.empty(), "a Proton launch is prepared");
        return valueOf(prepared.environment, "GAMEID");
    };
    expect(gameIdOf(windowsGame(Source::Gog, "1207658883")) == "umu-61500",
           "a GOG game gets the umu id of its product id");
    expect(gameIdOf(windowsGame(Source::Epic, "catnip")) == "umu-397540",
           "an Epic game gets the umu id of its app name, in any case");
    expect(gameIdOf(windowsGame(Source::Gog, "1")) == "umu-0", "a game the database lacks: umu-0");
    Game own = windowsGame(Source::Gog, "own");
    own.source = Source::Own;
    own.id = "own:1";
    own.artworkKey = "620";
    own.file = binary(dir / "Portal 2/portal2.exe");
    own.launch = LaunchSpec{.program = own.file.string(), .args = {}};
    expect(gameIdOf(own) == "umu-620", "an own game matched to a Steam app gets umu-<app id>");
    Game fumarole = windowsGame(Source::Steam, "692890");
    fumarole.fromFumarole = true;
    fumarole.launch = LaunchSpec{.program = "fumarole", .args = {"launch", "692890"}};
    const wine::Prepared viaUmu = wine::prepare(fumarole, choice);
    expect(viaUmu.refusal.empty() &&
               fumarole.launch.args ==
                   std::vector<std::string>{"launch", "692890", "--wine",
                                            (proton / "files/bin/wine").string(), "--wrapper",
                                            choice.umuRun.string()},
           "fumarole runs a Proton build through umu-run");
    expect(valueOf(viaUmu.environment, "GAMEID") == "umu-692890" &&
               valueOf(viaUmu.environment, "PROTONPATH") == proton.string() &&
               valueOf(viaUmu.environment, "WINEPREFIX").empty(),
           "a Steam game runs as umu-<app id>, in fumarole's own prefix");
    expect(fumarole.launch.shared && fumarole.launch.shared->environment == viaUmu.environment &&
               fumarole.launch.shared->start.back() == choice.umuRun.string(),
           "fumarole's Wine session runs through umu-run as its games do");
    Game gog = windowsGame(Source::Gog, "1207658883");
    Game epic = windowsGame(Source::Epic, "catnip");
    const wine::Prepared gogPrepared = wine::prepare(gog, choice);
    static_cast<void>(wine::prepare(epic, choice));
    const fs::path prefix = valueOf(gogPrepared.environment, "WINEPREFIX");
    expect(gog.launch.shared && gog.launch.shared == epic.launch.shared &&
               gog.launch.shared->key == prefix.string() &&
               gog.launch.shared->start.at(3) == choice.umuRun.string() &&
               gog.launch.shared->stop ==
                   std::vector<std::string>{(proton / "files/bin/wineserver").string(), "-k"} &&
               valueOf(gog.launch.shared->environment, "WINEPREFIX") == prefix.string() &&
               valueOf(gog.launch.shared->environment, "PROTONPATH") == proton.string() &&
               valueOf(gogPrepared.environment, "PROTON_VERB") == "run",
           "GOG and Epic games under Proton share their prefix's session, held through umu-run");
    expect(fs::is_regular_file(prefix / "opensu-session.js") && gog.launch.shared &&
               gog.launch.shared->start.at(5).starts_with("Z:\\") &&
               gog.launch.shared->start.at(5).ends_with("\\opensu-session.js"),
           "the session's holder script is written into the prefix, named as Wine sees it");
    expect(textOf(prefix / "opensu-session.js") == "WScript.Echo(\"openSU-session-ready\");\n"
                                                   "for (;;) WScript.Sleep(2147483647);\n",
           "the holder says it is up and sleeps, booting nothing itself");
    choice.umu = nullptr;
    expect(gameIdOf(windowsGame(Source::Gog, "1207658883")) == "umu-0",
           "no database read yet: umu-0");
}

/// Leaves in `prefix` what Proton build `build` writes there when it sets it up.
void setUpBy(const fs::path& prefix, const fs::path& build) {
    fs::create_directories(prefix);
    std::ofstream{prefix / "config_info"} << "11.0-100\n"
                                          << (build / "files/share/fonts/").string() << '\n'
                                          << (build / "files/lib/").string() << "\n\n0\n";
}

void prefixesOfAnotherBuildNeedAnUpdate(const fs::path& dir) {
    const fs::path older = dir / "runners/GE-Proton11-18";
    const fs::path newer = dir / "runners/GE-Proton11-19";
    const auto runner = [](const fs::path& build) {
        return wine::Runner{.name = build.filename().string(),
                            .wine = binary(build / "files/bin/wine"),
                            .proton = build,
                            .origin = wine::Origin::OpenSU};
    };
    wine::Choice choice{.runner = {},
                        .found = {runner(newer), runner(older)},
                        .dataDir = dir / "data",
                        .own = {},
                        .umuRun = binary(dir / "umu-run"),
                        .fumarolePrefix = dir / "fumarole/prefix"};
    const fs::path shared = wine::sharedPrefix(choice.dataDir);
    Game steam = windowsGame(Source::Steam, "692890");
    steam.id = "steam:692890";
    steam.fromFumarole = true;
    steam.launch = LaunchSpec{.program = "fumarole", .args = {"launch", "692890"}};
    const Game gog = windowsGame(Source::Gog, "1");
    const std::vector<Game> games{gog, steam};

    expect(wine::prefixUpdates(games, choice).empty() && !fs::exists(shared),
           "a prefix that does not exist is left alone");
    setUpBy(shared, newer);
    setUpBy(choice.fumarolePrefix, newer);
    expect(wine::prefixUpdates(games, choice).empty(), "the build that set a prefix up runs there");

    setUpBy(shared, older);
    setUpBy(choice.fumarolePrefix, older);
    const std::vector<wine::PrefixUpdate> updates = wine::prefixUpdates(games, choice);
    expect(updates.size() == 2 && updates[0].prefix == shared && updates[0].from == older &&
               updates[0].runner.proton == newer && updates[1].prefix == choice.fumarolePrefix,
           "another build set both up: both need an update");
    Game played = gog;
    Game playedSteam = steam;
    expect(wine::prepare(played, choice).refusal.empty() &&
               wine::prepare(playedSteam, choice).refusal.empty(),
           "the games can start");
    expect(played.launch.shared == updates[0].session,
           "a game started meanwhile joins its session");
    expect(playedSteam.launch.shared && playedSteam.launch.shared->key == updates[1].session.key &&
               playedSteam.launch.shared->start == updates[1].session.start,
           "and so does a game of fumarole's");
    expect(valueOf(updates[1].session.environment, "GAMEID") == umu::unknownGameId,
           "an update applies no game's fixes");

    expect(wine::prefixUpdates({}, choice).empty(), "a prefix without games is left alone");
    choice.pins[gog.id] = older / "files/bin/wine";
    expect(wine::prefixUpdates({gog}, choice).empty(),
           "games pinned to the build that set it up need no update");
    expect(wine::prefixUpdates({gog, windowsGame(Source::Epic, "2")}, choice).size() == 1,
           "a game with no pin decides before a pinned one");
    choice.pins.clear();
    fs::remove(shared / "config_info");
    expect(wine::prefixUpdates({gog}, choice).empty(),
           "a prefix Proton never ran in is left alone");
    choice.umuRun.clear();
    expect(wine::prefixUpdates({steam}, choice).empty(), "no umu-run: no Proton build runs");
}

void plainWinePrefixesAreUpdatedToo(const fs::path& dir) {
    const fs::path build = dir / "runners/wine-arm64-2";
    const wine::Runner runner{
        .name = "wine-arm64-2", .wine = binary(build / "bin/wine"), .origin = wine::Origin::OpenSU};
    wine::Choice choice{.runner = runner.wine,
                        .pins = {},
                        .found = {runner},
                        .dataDir = dir / "data",
                        .own = {},
                        .umuRun = {},
                        .fumarolePrefix = dir / "fumarole/prefix"};
    Game steam = windowsGame(Source::Steam, "21690");
    steam.id = "steam:21690";
    steam.fromFumarole = true;
    steam.launch = LaunchSpec{.program = "fumarole", .args = {"launch", "21690"}};
    fs::create_directories(build / "share/wine");
    std::ofstream{build / "share/wine/wine.inf"} << "";
    expect(wine::prefixUpdates({steam}, choice).empty(), "a prefix not made yet is left alone");
    fs::create_directories(choice.fumarolePrefix);
    std::ofstream{choice.fumarolePrefix / "system.reg"} << "";
    std::ofstream{choice.fumarolePrefix / ".update-timestamp"} << "1";
    const std::vector<wine::PrefixUpdate> updates = wine::prefixUpdates({steam}, choice);
    expect(updates.size() == 1 && updates[0].prefix == choice.fumarolePrefix &&
               updates[0].from.empty(),
           "a prefix another Wine set up last is updated before a game needs it");
    Game played = steam;
    expect(wine::prepare(played, choice).refusal.empty() && played.launch.shared &&
               played.launch.shared->key == updates[0].session.key &&
               played.launch.shared->start == updates[0].session.start,
           "a game started meanwhile joins its session");
}

void geProtonLaunchesGetTheirFixes(const fs::path& dir) {
    const fs::path proton = dir / "data/wine/runners/GE-Proton11-19";
    const fs::path wine = binary(proton / "files/bin/wine");
    std::ofstream{proton / "proton"} << "";
    const fs::path fixes = dir / "game-fixes.json";
    std::ofstream{fixes} << R"({"egs": {"default": {"verbs": ["vcrun2022"]}},
 "steam": {"357300": {"environment": {"SteamDeck": "0"}, "arguments": ["-dx11"],
                       "replace": [["Launcher.exe", "game.exe"]]}}})";
    const wine::Choice choice{.runner = wine,
                              .found = {{.name = "GE-Proton11-19", .wine = wine, .proton = proton}},
                              .dataDir = dir / "data",
                              .umuRun = binary(dir / "umu/umu-run"),
                              .fumarolePrefix = dir / "fumarole/prefix",
                              .protonFixes = fixes,
                              .programSwaps = {fixes}};
    const auto has = [](const std::vector<std::string>& in, const std::string& what) {
        return std::ranges::find(in, what) != in.end();
    };
    Game valve = windowsGame(Source::Epic, "Fortnite");
    expect(wine::prepare(valve, choice).refusal.empty() && valve.launch.shared &&
               valve.launch.shared->once.empty(),
           "a Proton build without protonfixes gets no fix");

    fs::create_directories(proton / "protonfixes");
    Game epic = windowsGame(Source::Epic, "Fortnite");
    expect(wine::prepare(epic, choice).refusal.empty() && epic.launch.shared &&
               has(epic.launch.shared->once, "STORE=egs") &&
               has(epic.launch.shared->once, "GAMEID=umu-0") &&
               has(epic.launch.shared->once, "PROTON_VERB=waitforexitandrun"),
           "what every Epic game needs is put in the prefix through Proton, once");

    Game steam = windowsGame(Source::Steam, "357300");
    steam.fromFumarole = true;
    steam.launch = LaunchSpec{.program = "fumarole", .args = {"launch", "357300"}};
    const umu::Database database;
    wine::Choice known = choice;
    known.umu = &database;
    const wine::Prepared prepared = wine::prepare(steam, known);
    expect(has(prepared.environment, "SteamDeck=0") && has(prepared.environment, "PROTON_VERB=run"),
           "a Steam game fumarole runs gets Steam's fix, and shares its prefix still");
    expect(steam.launch.args.size() > 2 && steam.launch.args.back() == "-dx11" &&
               steam.launch.args[steam.launch.args.size() - 2] == "--",
           "with the game's own arguments after fumarole's");
    expect(has(prepared.environment, "FUMAROLE_PROGRAM_SWAPS=Launcher.exe|game.exe"),
           "and its launcher passed over");
    expect(steam.launch.shared && steam.launch.shared->once.empty(),
           "and nothing runs for a fix that leaves the prefix alone");
}

void gamesDrawOpenGlThroughMetal(const fs::path& dir) {
    const fs::path build = dir / "runners/wine-arm64-1";
    const fs::path program = binary(build / "bin/wine");
    const wine::Choice choice{.runner = program,
                              .found = {{"wine-arm64-1", program}},
                              .dataDir = dir / "data",
                              .fumarolePrefix = dir / "fumarole/prefix"};
    const auto throughMetal = [&](Source source) {
        Game game = windowsGame(source, "7");
        game.fromFumarole = source == Source::Steam;
        const std::vector<std::string> environment = wine::prepare(game, choice).environment;
        return std::ranges::find(environment,
                                 "WINEDLLPATH_PREPEND=" + (build / "lib/winemetalgl").string()) !=
               environment.end();
    };
    expect(!throughMetal(Source::Steam), "a runner without OpenGL through Metal is given none");
    fs::create_directories(build / "lib/winemetalgl");
    expect(throughMetal(Source::Steam) && throughMetal(Source::Gog),
           "every store's games draw their OpenGL through Metal");
}

void androidsWineRunsFumarolesGames(const fs::path& dir) {
    const fs::path build = dir / "runners/wine-android-11.22-1";
    const fs::path program = binary(build / wine::android::wineInBuild);
    expect(wine::android::buildOf(program) == build &&
               wine::android::buildOf("/usr/bin/wine").empty(),
           "Wine for Android is told by its layout");
    expect(!wine::android::showsInWindow("wine-android-11.22-5") &&
               wine::android::showsInWindow("wine-android-11.22-6") &&
               wine::android::showsInWindow("wine-android-11.23-1") &&
               wine::android::showsInWindow("wine-android-12.0-1") &&
               wine::android::showsInWindow("wine-android-mine"),
           "one that shows its games in openSU's window is told by its version");
    binary(build / "dxvk/arm64ec/d3d11.dll");
    binary(build / "dxvk/x32/d3d11.dll");
    binary(build / "dxvk/x32/dxgi.dll");
    std::ofstream{build / "dxvk/revision"} << "abc";

    wine::Choice choice{.runner = program,
                        .pins = {},
                        .found = {},
                        .dataDir = dir / "data",
                        .own = {},
                        .umuRun = {},
                        .fumarolePrefix = dir / "fumarole/prefix"};
    Game game = windowsGame(Source::Steam, "1145360");
    game.fromFumarole = true;
    game.launch = LaunchSpec{.program = "libfumarole.so", .args = {"launch", "1145360"}};
    const wine::Prepared prepared = wine::prepare(game, choice);
    expect(prepared.refusal.empty() && !game.launch.shared &&
               game.launch.args ==
                   std::vector<std::string>{"launch", "1145360", "--wine", program.string()},
           "a game under Wine for Android starts alone, without a session held for it");
    expect(prepared.environment ==
               std::vector<std::string>{"WINEDLLOVERRIDES=d3d11,dxgi=n,b",
                                        "WINEPREFIX=" + choice.fumarolePrefix.string()},
           "it draws through the build's DXVK, in the prefix its Activity joins");
    const fs::path windows = choice.fumarolePrefix / "drive_c/windows";
    expect(fs::exists(windows / "system32/d3d11.dll") &&
               fs::exists(windows / "syswow64/dxgi.dll") &&
               !fs::exists(windows / "system32/dxgi.dll"),
           "the build's DXVK is put in the prefix, each kind in its own folder");
    fs::remove(windows / "system32/d3d11.dll");
    static_cast<void>(wine::prepare(game, choice));
    expect(!fs::exists(windows / "system32/d3d11.dll"), "the same DXVK is not placed twice");
    std::ofstream{build / "dxvk/revision"} << "def";
    static_cast<void>(wine::prepare(game, choice));
    expect(fs::exists(windows / "system32/d3d11.dll"), "another DXVK replaces it");
}

void ownBuildRunsAProtonPrefix(const fs::path& dir) {
    const fs::path build = dir / "data/wine/runners/wine-opensu-11-19-1";
    const fs::path own = binary(build / "bin/wine");
    fs::create_directories(build / "share/wine/mono");
    fs::create_directories(build / "share/wine/gecko");
    const fs::path proton = dir / "data/wine/runners/GE-Proton11-19";
    binary(proton / "files/bin/wine");
    std::ofstream{proton / "proton"} << "";
    const umu::Database database = umu::Database::parse(
        R"([{"title": "Age of Wonders", "umu_id": "umu-61500", "codename": "2", "store": "gog"}])");
    wine::Choice choice{.runner = {},
                        .found = wine::discover(wine::Search{.executablePath = {},
                                                             .managed = dir / "data/wine/runners"}),
                        .dataDir = dir / "data",
                        .umuRun = {},
                        .fumarolePrefix = dir / "fumarole/prefix",
                        .umu = &database};
    expect(choice.found.size() == 2 && choice.found[1].origin == wine::Origin::OpenSUWine,
           "openSU's own Wine build is found beside GE-Proton");
    expect(wine::displayName("wine-opensu-11-19-1") == OPENSU_DISPLAY_NAME " Wine 11-19-1",
           "and named for openSU");
    expect(!wine::resolve(choice, "gog:2"), "Automatic never takes it");

    choice.runner = own;
    const fs::path prefix = wine::sharedPrefix(choice.dataDir);
    fs::create_directories(prefix);
    fs::create_directory_symlink(".", prefix / "pfx");
    setUpBy(prefix, proton);
    Game game = windowsGame(Source::Gog, "2");
    const wine::Prepared prepared = wine::prepare(game, choice);
    expect(prepared.refusal.empty() && game.launch.args.back() == prefix.string(),
           "it runs in the prefix Proton made");
    expect(prepared.environment ==
               std::vector<std::string>{"SteamAppId=61500", "SteamGameId=61500"},
           "with the ids its Wine finds a game's fixes by");
    expect(game.launch.shared && game.launch.shared->ready != nullptr &&
               game.launch.shared->start.at(3) == own.string(),
           "its session is held by its own Wine, after taking the prefix over");
    expect(wine::prefixUpdates({game}, choice).size() == 1, "which the background does too");

    Game fumarole = windowsGame(Source::Steam, "357300");
    fumarole.fromFumarole = true;
    fumarole.launch = LaunchSpec{.program = "fumarole", .args = {"launch", "357300"}};
    expect(wine::prepare(fumarole, choice).refusal.empty() &&
               fumarole.launch.args ==
                   std::vector<std::string>{"launch", "357300", "--wine", own.string()},
           "a Steam game fumarole installed runs under it with no umu-run");
    expect(fumarole.launch.shared &&
               fumarole.launch.shared->key == choice.fumarolePrefix.string() &&
               game.launch.shared && fumarole.launch.shared->ready == game.launch.shared->ready,
           "after fumarole's prefix is taken over");

    const fs::path windows = prefix / "drive_c/windows";
    fs::create_directories(windows / "system32");
    fs::create_directories(windows / "syswow64");
    const auto marked = [](const fs::path& file) {
        std::ofstream{file} << std::string(0x40, 'M') << "Wine builtin DLL" << std::string(32, 0);
    };
    fs::create_symlink(proton / "files/lib/kernel32.dll", windows / "system32/kernel32.dll");
    fs::create_symlink("d3dx.dll", windows / "system32/inside.dll");
    marked(windows / "system32/ntdll.dll");
    for (const char* name : {"system32/D3D11.dll", "system32/ddraw.dll", "syswow64/ddraw.dll",
                             "syswow64/ddraw_.dll", "system32/d3dx.dll"}) {
        std::ofstream{windows / name} << "MZ";
    }
    std::ofstream{prefix / ".update-timestamp"} << "1";
    std::ofstream{prefix / "drive_c/save.dat"} << "1";
    std::string failure;
    const bool taken =
        game.launch.shared && game.launch.shared->ready(game.launch.shared->key, failure);
    expect(taken, "the prefix is taken over");
    const auto there = [](const fs::path& path) {
        return fs::exists(fs::symlink_status(path));
    };
    for (const char* gone : {"system32/kernel32.dll", "system32/ntdll.dll", "system32/D3D11.dll",
                             "syswow64/ddraw.dll", "syswow64/ddraw_.dll"}) {
        expect(!there(windows / gone), "Proton's links, Wine's files and the added DLLs go");
    }
    for (const char* kept : {"system32/inside.dll", "system32/ddraw.dll", "system32/d3dx.dll"}) {
        expect(there(windows / kept), "what a game or winetricks put there stays");
    }
    expect(there(prefix / "drive_c/save.dat") && !there(prefix / ".update-timestamp") &&
               !there(prefix / "config_info"),
           "the saves stay, and Wine and Proton both set the prefix up again");
    expect(wine::prefixUpdates({game}, choice).empty(), "it is taken over once");
}

/// Wine stamps a prefix as set up before it is.
void aSetupCutShortIsDoneAgain(const fs::path& dir) {
    const fs::path own = binary(dir / "data/wine/runners/wine-opensu-11-19-1/bin/wine");
    std::ofstream{own} << R"(#!/bin/sh
case "$1" in
wineboot) echo boot >>"$WINEPREFIX/boots"; echo 1 >"$WINEPREFIX/.update-timestamp" ;;
cscript) echo openSU-session-ready; sleep 1 ;;
esac
)";
    std::ofstream{binary(own.parent_path() / "wineserver")} << "#!/bin/sh\n";
    wine::Choice choice{.runner = own,
                        .found = wine::discover(wine::Search{.executablePath = {},
                                                             .managed = dir / "data/wine/runners"}),
                        .dataDir = dir / "data"};
    Game game = windowsGame(Source::Gog, "2");
    expect(wine::prepare(game, choice).refusal.empty() && game.launch.shared,
           "the game gets a session");
    const fs::path prefix = wine::sharedPrefix(choice.dataDir);
    const auto bootsAfterStart = [&] {
        std::vector<std::string> args = game.launch.shared->environment;
        args.insert(args.end(), game.launch.shared->start.begin(), game.launch.shared->start.end());
        expect(opensu::launch::child::run("/usr/bin/env", args, std::chrono::seconds{20}) == 0,
               "the session comes up");
        std::ifstream boots{prefix / "boots"};
        return std::count(std::istreambuf_iterator<char>{boots}, {}, '\n');
    };
    expect(bootsAfterStart() == 1, "a new prefix is set up first");
    expect(bootsAfterStart() == 1, "and only once");
    std::ofstream{prefix / ".opensu-setup"} << "";
    expect(bootsAfterStart() == 2, "one whose setup never ended is set up again");
    expect(!fs::exists(prefix / ".opensu-setup"), "and is whole then");
}

int main() try {
    macRevisionsAreVersions();
    namesReadAsWords();
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "wine"};
    runnersAreFound(scratch.path() / "found");
    automaticTakesTheFirstThatRuns(scratch.path() / "automatic");
    prefixesAreReadiedForTheRunner(scratch.path() / "saves");
    prefixesAreSharedUnlessOwn(scratch.path() / "prefixes");
    savesFollowAMacsRunner(scratch.path() / "mac-saves");
    aMacHasTwoLinesOfWine(scratch.path() / "mac-lines");
    launchesGetTheRunnerAndPrefix(scratch.path() / "launch");
    plainWineIsStoppedAndAsksForNothing(scratch.path() / "plain");
    protonLaunchesGetTheirUmuId(scratch.path() / "umu");
    prefixesOfAnotherBuildNeedAnUpdate(scratch.path() / "updates");
    plainWinePrefixesAreUpdatedToo(scratch.path() / "plain-updates");
    ownBuildRunsAProtonPrefix(scratch.path() / "own");
    androidsWineRunsFumarolesGames(scratch.path() / "android");
    geProtonLaunchesGetTheirFixes(scratch.path() / "fixes");
    gamesDrawOpenGlThroughMetal(scratch.path() / "opengl");
    aSetupCutShortIsDoneAgain(scratch.path() / "setup");
    std::printf("wine: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
