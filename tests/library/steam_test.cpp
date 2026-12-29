// The Steam source, exercised against a synthetic installation.
//
// A real tree with one installed game, one Steam component, one known-but-absent
// game, artwork in the modern and legacy layouts, a user profile, and a second
// library folder reached both directly and through the install root.
#include "library/game_builds.hpp"
#include "library/steam.hpp"
#include "library/steam_host.hpp"
#include "library/store_builds.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;
using opensu::library::Game;
using opensu::library::steam::Library;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

void write(const fs::path& path, const std::string& body) {
    fs::create_directories(path.parent_path());
    std::ofstream out{path, std::ios::binary};
    out << body;
}

/// `path` as Steam writes it in a VDF string, its backslashes escaped.
std::string vdfText(const fs::path& path) {
    std::string text;
    for (const char c : path.string()) {
        if (c == '\\') {
            text.push_back('\\');
        }
        text.push_back(c);
    }
    return text;
}

struct Fixture {
    opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "steam"};
    fs::path base = scratch.path();
    fs::path root;
    fs::path extra;

    Fixture() {
        root = base / "Steam";
        extra = base / "Games";

        write(root / "steamapps" / "common" / "Portal 2" / "bin" / "portal2.exe", "MZ");
        fs::create_directories(root / "config" / "grid");
        fs::create_directories(root / "appcache" / "librarycache" / "440");
        fs::create_directories(root / "userdata" / "1234567" / "config");
        write(extra / "steamapps" / "common" / "Deep Game" / "Game" / "Binaries" / "Win64" /
                  "DeepGame.exe",
              "MZ");

        // The install root is also listed as library "0", which is how Steam
        // records it; it must not be read twice.
        write(root / "steamapps" / "libraryfolders.vdf",
              "\"libraryfolders\"\n"
              "{\n"
              "\t\"0\"\n\t{\n\t\t\"path\"\t\t\"" +
                  vdfText(root) +
                  "\"\n\t}\n"
                  "\t\"1\"\n\t{\n\t\t\"path\"\t\t\"" +
                  vdfText(extra) +
                  "\"\n"
                  "\t\t\"contentid\"\t\t\"8019845413043883551\"\n\t}\n"
                  "}\n");

        write(root / "steamapps" / "appmanifest_440.acf",
              "\"AppState\"\n{\n\t\"appid\"\t\t\"440\"\n\t\"name\"\t\t\"Portal 2\"\n"
              "\t\"installdir\"\t\t\"Portal 2\"\n\t\"StateFlags\"\t\t\"4\"\n}\n");

        // Known to Steam, but its directory is gone: not installed.
        write(root / "steamapps" / "appmanifest_620.acf",
              "\"AppState\"\n{\n\t\"appid\"\t\t\"620\"\n\t\"name\"\t\t\"Portal 2\"\n"
              "\t\"installdir\"\t\t\"Portal 2 (Missing)\"\n\t\"StateFlags\"\t\t\"1026\"\n"
              "\t\"BytesToDownload\"\t\t\"2000\"\n\t\"BytesDownloaded\"\t\t\"500\"\n"
              "\t\"BytesToStage\"\t\t\"2000\"\n\t\"BytesStaged\"\t\t\"0\"\n}\n");

        // One of Steam's own components, which is not a game.
        write(root / "steamapps" / "appmanifest_2805730.acf",
              "\"AppState\"\n{\n\t\"appid\"\t\t\"2805730\"\n\t\"name\"\t\t\"Proton 9.0\"\n"
              "\t\"installdir\"\t\t\"Proton 9.0 (Beta)\"\n\t\"StateFlags\"\t\t\"4\"\n}\n");

        // Installed with an update Steam has not applied yet, as a manifest Steam wrote reads.
        write(extra / "steamapps" / "appmanifest_999.acf",
              "\"AppState\"\n{\n\t\"appid\"\t\t\"999\"\n\t\"name\"\t\t\"Deep Game\"\n"
              "\t\"installdir\"\t\t\"Deep Game\"\n\t\"StateFlags\"\t\t\"6\"\n"
              "\t\"buildid\"\t\t\"24599756\"\n\t\"UpdateResult\"\t\t\"0\"\n"
              "\t\"TargetBuildID\"\t\t\"25607578\"\n}\n");

        write(root / "appcache" / "librarycache" / "440" / "library_600x900.jpg", "portrait");
        write(root / "appcache" / "librarycache" / "440" / "library_hero.jpg", "landscape");
        write(root / "appcache" / "librarycache" / "440" / "logo.png", "logo");
        // 620 only has the legacy grid image.
        write(root / "config" / "grid" / "620p.jpg", "legacy");
        // 999 has none.

        // Steam's current cache keeps each image in a hashed folder of its own.
        write(root / "steamapps" / "appmanifest_777.acf",
              "\"AppState\"\n{\n\t\"appid\"\t\t\"777\"\n\t\"name\"\t\t\"Hashed Game\"\n"
              "\t\"installdir\"\t\t\"Portal 2\"\n\t\"StateFlags\"\t\t\"4\"\n}\n");
        write(root / "appcache" / "librarycache" / "777" / "ac2f07" / "library_600x900.jpg",
              "portrait");
        write(root / "appcache" / "librarycache" / "777" / "5925343" / "library_hero.jpg", "hero");

        write(root / "userdata" / "1234567" / "config" / "localconfig.vdf",
              "\"UserLocalConfigStore\"\n{\n\t\"Software\"\n\t{\n\t\t\"Valve\"\n\t\t{\n"
              "\t\t\t\"Steam\"\n\t\t\t{\n\t\t\t\t\"Apps\"\n\t\t\t\t{\n"
              "\t\t\t\t\t\"440\"\n\t\t\t\t\t{\n\t\t\t\t\t\t\"LastPlayed\"\t\t\"1700000000\"\n"
              "\t\t\t\t\t\t\"Playtime\"\t\t\"145\"\n\t\t\t\t\t}\n\t\t\t\t}\n"
              "\t\t\t\t\"Favorites\"\n\t\t\t\t{\n\t\t\t\t\t\"440\"\t\t\"1\"\n\t\t\t\t}\n"
              "\t\t\t}\n\t\t}\n\t}\n}\n");
        // Current clients keep the Favorites collection in the cloud storage file.
        write(root / "userdata" / "1234567" / "config" / "cloudstorage" /
                  "cloud-storage-namespace-1.json",
              R"([["user-collections.favorite",{"key":"user-collections.favorite","timestamp":1,)"
              R"("value":"{\"id\":\"favorite\",\"name\":\"Favorites\",\"added\":[620],)"
              R"(\"removed\":[]}"}],["user-collections.uc-x",{"key":"user-collections.uc-x",)"
              R"("timestamp":1,"is_deleted":true}]])");
    }
};

const Game* find(const std::vector<Game>& games, const std::string& id) {
    for (const Game& game : games) {
        if (game.id == id) {
            return &game;
        }
    }
    return nullptr;
}

} // namespace

/// One build in `fumarole installed --json`'s array.
std::string installedBuild(const std::string& appId, const std::string& os, const fs::path& path,
                           const std::string& name = "") {
    return "{\"app_id\":" + appId + ",\"name\":\"" + (name.empty() ? "App " + appId : name) +
           "\",\"os\":\"" + os + "\",\"path\":\"" + path.string() +
           "\",\"state\":\"installed\",\"build_id\":\"1\"}";
}

/// A fumarole that lists `installed` builds and `owned` games, noting each `library` in `asked`,
/// and answers an update check with `updates`.
void writeFumarole(const fs::path& program, const std::vector<std::string>& installed,
                   const std::string& owned = "[]", const fs::path& asked = {},
                   const std::string& updates = "[]") {
    std::string builds = "[";
    for (const std::string& build : installed) {
        if (builds.size() > 1) {
            builds += ',';
        }
        builds += build;
    }
    builds += ']';
    const std::string note = asked.empty() ? "" : "echo x >> '" + asked.string() + "'; ";
    write(program, "#!/bin/sh\ncase \"$1\" in\ninstalled) echo '" + builds + "' ;;\nlibrary) " +
                       note + "echo '{\"owned\":" + owned + ",\"updates\":" + updates +
                       "}' ;;\nupdates) echo '" + updates + "' ;;\nesac\n");
    fs::permissions(program, fs::perms::owner_exec, fs::perm_options::add);
}

void fumaroleInstallsAreSteamGames(const Fixture& fixture, const Library& library) {
    const fs::path data = fixture.base / "fumarole";
    const fs::path apps = data / "apps";
    fs::create_directories(apps / "Snakebird");
    fs::create_directories(apps / "Mac");
    fs::create_directories(apps / "macos" / "Both");
    fs::create_directories(apps / "windows" / "Both");
    const fs::path program = fixture.base / "bin" / "fumarole";
    writeFumarole(program, {installedBuild("228980", "windows", apps / "Snakebird"),
                            installedBuild("357300", "windows", apps / "Snakebird"),
                            installedBuild("440", "windows", apps / "Snakebird"),
                            installedBuild("357301", "linux", apps / "Snakebird"),
                            installedBuild("357302", "windows", apps / "Gone"),
                            installedBuild("357303", "macos", apps / "Mac"),
                            installedBuild("357304", "macos", apps / "macos" / "Both"),
                            installedBuild("357304", "windows", apps / "windows" / "Both"),
                            installedBuild("357305", std::string{opensu::library::fumaroleHostOs},
                                           apps / "macos" / "Both"),
                            installedBuild("357305", "windows", apps / "windows" / "Both"),
                            installedBuild("999", std::string{opensu::library::fumaroleHostOs},
                                           fixture.extra / "steamapps" / "common" / "Deep Game")});
    opensu::library::steam::Provider provider{
        library, opensu::library::fumarole::Installs{.program = program, .dataDir = data}, true};
    const std::vector<Game> games = provider.list(std::stop_token{});
    const Game* snakebird = find(games, "steam:357300");
    expect(snakebird != nullptr && snakebird->installed && snakebird->windowsInstall &&
               snakebird->fromFumarole && snakebird->launch.program == program.string() &&
               snakebird->launch.args ==
                   std::vector<std::string>{"launch", "357300", "--os", "windows"} &&
               snakebird->processHint == "\\Snakebird\\",
           "a Windows install fumarole made is a Steam game it launches, watched by its Wine path");
    const Game* portal = find(games, "steam:440");
    expect(portal != nullptr && portal->launch.program == "steam" && !portal->fromFumarole,
           "a game Steam has installed stays Steam's");
    // Where fumarole installs this OS's own builds, its Windows one is the game's other build.
    const bool beside = !opensu::library::fumaroleOwnOs.empty();
    expect(portal != nullptr && portal->steamAndFumarole == !beside &&
               portal->otherBuild.has_value() == beside,
           "and says fumarole has a copy too");
    expect(snakebird != nullptr && !snakebird->steamAndFumarole, "one only fumarole has does not");
    opensu::library::steam::CopyPicks picks{{"steam:440"}};
    opensu::library::steam::Provider picking{
        library, opensu::library::fumarole::Installs{.program = program, .dataDir = data},
        true,    false,
        {},      &picks};
    const std::vector<Game> picked = picking.list(std::stop_token{});
    const Game* moved = find(picked, "steam:440");
    expect(beside || (moved != nullptr && portal != nullptr && moved->steamAndFumarole &&
                      moved->fromFumarole && moved->launch.program == program.string() &&
                      moved->installFolder == apps / "Snakebird" && moved->title == portal->title &&
                      moved->playtimeMinutes == portal->playtimeMinutes),
           "picked, fumarole's copy is the one played, with what Steam knows of the game");
    picks.set({});
    const std::vector<Game> back = picking.list(std::stop_token{});
    expect(find(back, "steam:440") != nullptr && !find(back, "steam:440")->fromFumarole,
           "and Steam's again once the pick is taken back");
    // Steam runs 440 under Proton, so its Windows build is the one installed; 777 is native.
    const fs::path config = fixture.root / "config" / "config.vdf";
    write(config, R"("InstallConfigStore" { "Software" { "Valve" { "Steam" { "CompatToolMapping" {
              "440" { "name" "proton_9" "config" "" "priority" "250" } } } } } })");
    opensu::library::steam::Provider noClient{
        library, opensu::library::fumarole::Installs{.program = program, .dataDir = data}, false};
    const std::vector<Game> steamless = noClient.list(std::stop_token{});
    fs::remove(config);
    if (opensu::library::fumaroleOwnOs.empty()) {
        const Game* portalHere = find(steamless, "steam:440");
        const Game* native = find(steamless, "steam:777");
        expect(portalHere != nullptr && portalHere->fromFumarole && portalHere->windowsInstall &&
                   portalHere->launch.program == program.string() &&
                   portalHere->launch.args == std::vector<std::string>{"launch", "440"} &&
                   portalHere->processHint == "\\Portal 2\\",
               "in a run with no Steam client, a Windows build Steam installed launches through "
               "fumarole");
        expect(native != nullptr && native->fromFumarole && !native->windowsInstall &&
                   native->launch.program == program.string() &&
                   native->processHint == (native->installFolder / "").string(),
               "and so does this OS's own build, watched by its folder");
    }
    const Game* deep = find(games, "steam:999");
    expect(deep != nullptr && deep->installed && !deep->updateAvailable &&
               deep->launch.program == "steam" && !deep->fromFumarole,
           "a Steam install fumarole updated in its folder has no update left, and stays Steam's");
    if (deep != nullptr) {
        opensu::library::steam::CopyPicks shared{{"steam:999"}};
        opensu::library::steam::Provider sharing{
            library, opensu::library::fumarole::Installs{.program = program, .dataDir = data},
            true,    false,
            {},      &shared};
        const std::vector<Game> either = sharing.list(std::stop_token{});
        const Game* through = find(either, "steam:999");
        expect(deep->steamAndFumarole && through != nullptr && through->fromFumarole &&
                   through->launch.program == program.string() &&
                   through->installFolder == deep->installFolder &&
                   std::ranges::count(either, "steam:999", &Game::id) == 1,
               "one install both have is one game, run through whichever is picked");
    }
    const Game* linuxOwn = find(games, "steam:357301");
    expect((linuxOwn != nullptr) == (opensu::library::fumaroleHostOs == "linux") &&
               (linuxOwn == nullptr ||
                (!linuxOwn->windowsInstall && linuxOwn->launch.args.back() == "linux")),
           "a Linux install runs as it is on Linux, and is not listed elsewhere");
    expect(find(games, "steam:357302") == nullptr, "an install whose folder is gone is not listed");
    const Game* mac = find(games, "steam:357303");
    if (opensu::library::fumaroleOwnOs.empty()) {
        expect(mac == nullptr, "a macOS install is not listed where fumarole cannot run it");
    } else {
        expect(mac != nullptr && mac->installed && !mac->windowsInstall && mac->fromFumarole &&
                   mac->launch.args ==
                       std::vector<std::string>{"launch", "357303", "--os", "macos"} &&
                   mac->processHint == (apps / "Mac" / "").string(),
               "a macOS install fumarole made runs as it is, watched by its folder");
    }
    expect(find(games, "steam:228980") == nullptr, "Steam's redistributables are no game");
    const Game* both = find(games, "steam:357304");
    const std::string ownOs{opensu::library::fumaroleOwnOs};
    expect(both != nullptr &&
               std::ranges::count(games, std::string{"steam:357304"}, &Game::id) == 1 &&
               both->launch.args.back() == (ownOs.empty() ? "windows" : ownOs) &&
               both->windowsInstall == ownOs.empty(),
           "a game with both builds kept is listed once, as this OS's own where it runs");
    if (opensu::library::fumaroleHostOs != "windows") {
        const auto two = std::ranges::find(games, "steam:357305", &Game::id);
        expect(two != games.end() && !two->windowsInstall && two->otherBuild &&
                   two->otherBuild->windowsInstall &&
                   two->otherBuild->launch.args.back() == "windows",
               "with both builds installed, neither hides the other");
        std::vector<Game> picks{*two};
        opensu::library::applyBuildPicks(picks, {"steam:357305"}, {});
        expect(picks[0].windowsInstall && picks[0].launch.args.back() == "windows" &&
                   picks[0].otherBuild && !picks[0].otherBuild->windowsInstall,
               "a game set to its Windows build before plays that one first");
    }
    opensu::library::steam::Provider without{
        library, opensu::library::fumarole::Installs{.program = {}, .dataDir = data}, false};
    const std::vector<Game> plain = without.list(std::stop_token{});
    expect(find(plain, "steam:357300") == nullptr,
           "without the fumarole program its records are not read");
    expect(find(plain, "steam:440") != nullptr && !find(plain, "steam:440")->fromFumarole,
           "without the fumarole program a game Steam installed stays Steam's");
}

/// With no Steam here, fumarole's owned games it can install are listed, not installed, once.
void fumaroleOwnedWithoutSteam(const Fixture& fixture) {
    const fs::path data = fixture.base / "fumarole-owned";
    const fs::path apps = data / "apps";
    fs::create_directories(apps / "Snakebird");
    const fs::path program = fixture.base / "bin" / "fumarole-owned";
    const fs::path asked = fixture.base / "owned-asked";
    writeFumarole(program, {installedBuild("357300", "windows", apps / "Snakebird", "Snakebird")},
                  "[{\"app_id\":357300,\"name\":\"Snakebird\",\"os\":[\"windows\"]},"
                  "{\"app_id\":858710,\"name\":\"Gravity Circuit\",\"os\":[\"windows\","
                  "\"macos\"]},{\"app_id\":9,\"name\":\"Mac Only\",\"os\":[\"macos\"]}]",
                  asked);
    const Library none = Library::discover(fixture.base / "no-steam-home", {});
    opensu::library::steam::Provider provider{
        none, opensu::library::fumarole::Installs{.program = program, .dataDir = data}, true};
    std::vector<Game> games = provider.list(std::stop_token{});
    const Game* gravity = find(games, "steam:858710");
    expect(gravity != nullptr && !gravity->installed && gravity->fromFumarole &&
               gravity->title == "Gravity Circuit" && gravity->builds.windows &&
               gravity->builds.mac,
           "an owned game fumarole can install is a Steam game not installed");
    expect(find(games, "steam:357300") != nullptr && find(games, "steam:357300")->installed &&
               std::ranges::count(games, std::string{"steam:357300"}, &Game::id) == 1,
           "an owned game fumarole installed is listed once, installed");
    expect((find(games, "steam:9") != nullptr) == !opensu::library::fumaroleOwnOs.empty(),
           "a game with only a macOS build is offered where fumarole installs those");
    const auto timesAsked = [&asked] {
        std::ifstream calls{asked};
        return std::count(std::istreambuf_iterator<char>{calls}, {}, '\n');
    };
    games = provider.list(std::stop_token{});
    expect(timesAsked() == 1 && find(games, "steam:858710") != nullptr,
           "the owned list is asked once and kept");
    provider.askAnew();
    static_cast<void>(provider.list(std::stop_token{}));
    static_cast<void>(provider.list(std::stop_token{}));
    expect(timesAsked() == 2, "a refresh the player asks for asks for it again, once");

    using opensu::library::fumarole::parseLaunchStep;
    expect(parseLaunchStep(R"({"event":"making-program","app_id":1,"step":"client-files",)"
                           R"("bytes_done":5,"bytes_total":10})") ==
                   "Downloading Steam's files · 50%" &&
               !parseLaunchStep(R"({"event":"making-program","app_id":1,"step":"making",)"
                                R"("bytes_done":0,"bytes_total":0})")
                    .value_or("")
                    .empty(),
           "the steps of a program Steam makes are told");
    expect(parseLaunchStep(R"({"event":"making-program","step":"made"})") == "" &&
               parseLaunchStep(R"({"event":"program-not-made","reason":"x"})") == "",
           "and end with it");
    expect(!parseLaunchStep(R"({"event":"windows-setup"})").value_or("").empty(),
           "setting up Windows is told");
    expect(!parseLaunchStep("half a li") && !parseLaunchStep(R"({"event":"plan"})"),
           "other lines say nothing of it");

    using opensu::library::fumarole::installFailure;
    using opensu::library::fumarole::installProgress;
    const auto progress = installProgress(
        R"({"event":"progress","app_id":1,"bytes_done":25,"bytes_total":100,"bytes_per_second":5})");
    expect(progress && progress->fraction == 0.25 &&
               progress->transfer ==
                   opensu::library::Transfer{
                       .done = 25, .total = 100, .perSecond = 5, .secondsLeft = 15},
           "a progress event is the share, the bytes, the rate and the time left");
    expect(!installProgress(R"({"event":"installed","app_id":1})") &&
               !installProgress("[2026-11-20T08:04:26.872Z] [licences] 448 licences"),
           "other lines are no progress");
    expect(installFailure("[2026-11-20T08:04:26.933Z] [fumarole:error] app 1 is not owned by this "
                          "account") == "app 1 is not owned by this account",
           "fumarole's error line is the failure");
}

/// A failed listing of the owned games keeps the last good list, from this run or kept on disk, and
/// asks again; only a sign-out forgets it.
void fumaroleFailedListKeepsGames(const Fixture& fixture) {
    const fs::path data = fixture.base / "fumarole-failing";
    const fs::path program = fixture.base / "bin" / "fumarole-failing";
    const fs::path kept = fixture.base / "cache" / "fumarole-owned.json";
    const auto stub = [&program](const std::string& list, const std::string& auth) {
        write(program, "#!/bin/sh\ncase \"$1\" in\ninstalled) echo '[]' ;;\nlibrary) " + list +
                           " ;;\nauth) " + auth + " ;;\nupdates) echo '[]' ;;\nesac\n");
        fs::permissions(program, fs::perms::owner_exec, fs::perm_options::add);
    };
    const std::string good =
        "echo '{\"owned\":[{\"app_id\":858710,\"name\":\"Gravity Circuit\",\"os\":[\"windows\"]}],"
        "\"updates\":[]}'";
    const std::string failing = "echo '[x] [fumarole:error] logon failed: LoggedInElsewhere' >&2; "
                                "exit 1";
    const Library none = Library::discover(fixture.base / "no-steam-home", {});
    const opensu::library::fumarole::Installs installs{.program = program, .dataDir = data};

    stub(good, "echo player");
    opensu::library::steam::Provider first{none, installs, true, false, kept};
    expect(find(first.list(std::stop_token{}), "steam:858710") != nullptr && fs::exists(kept) &&
               !first.listAgainIn(),
           "a good owned list is listed and kept on disk");

    stub(failing, "echo player");
    expect(find(first.list(std::stop_token{}), "steam:858710") != nullptr,
           "the owned list from this run stays");
    opensu::library::steam::Provider later{none, installs, true, false, kept};
    const std::vector<Game> games = later.list(std::stop_token{});
    expect(find(games, "steam:858710") != nullptr &&
               later.listAgainIn() == opensu::library::steam::ownedRetryAfter,
           "a failed listing at start keeps the list kept on disk and asks again");
    stub(good, "echo player");
    expect(find(later.list(std::stop_token{}), "steam:858710") != nullptr && !later.listAgainIn(),
           "the next good listing stops asking again");

    stub(failing, "echo player");
    opensu::library::steam::Provider keepsNothing{none, installs, true};
    expect(find(keepsNothing.list(std::stop_token{}), "steam:858710") == nullptr &&
               keepsNothing.listAgainIn().has_value(),
           "a failed first listing with nothing kept lists no owned game and asks again");

    stub(failing, "exit 1");
    opensu::library::steam::Provider signedOut{none, installs, true, false, kept};
    bool refused = false;
    try {
        static_cast<void>(signedOut.list(std::stop_token{}));
    } catch (const opensu::library::fumarole::SignedOut&) {
        refused = true;
    }
    expect(refused && !fs::exists(kept), "a sign-out forgets the kept list");

    stub(failing, "echo player");
    try {
        static_cast<void>(installs.library());
        expect(false, "a failed listing throws");
    } catch (const opensu::library::fumarole::SignedOut&) {
        expect(false, "a failed listing while signed in is no sign-out");
    } catch (const std::runtime_error& error) {
        expect(std::string{error.what()}.ends_with("logon failed: LoggedInElsewhere"),
               "a failed listing says fumarole's own error");
    }
}

/// While Steam refuses the kept sign-in for now, the last list stays, the player is told to wait
/// and fumarole is asked nothing more that signs in until the wait is over or the player refreshes.
void fumaroleRefusedSignInWaits(const Fixture& fixture) {
    using opensu::library::fumarole::SignInRefused;
    const fs::path data = fixture.base / "fumarole-refused";
    const fs::path program = fixture.base / "bin" / "fumarole-refused";
    const fs::path asked = fixture.base / "fumarole-refused-asked";
    const fs::path kept = fixture.base / "cache" / "fumarole-refused-owned.json";
    const std::string note = "echo x >> '" + asked.string() + "'; ";
    const auto stub = [&](const std::string& list, const std::string& updates) {
        write(program, "#!/bin/sh\ncase \"$1\" in\ninstalled) echo '[]' ;;\nlibrary) " + note +
                           list + " ;;\nupdates) " + note + updates +
                           " ;;\nweb-session) exit 75 ;;\nauth) echo player ;;\nesac\n");
        fs::permissions(program, fs::perms::owner_exec, fs::perm_options::add);
    };
    const auto timesAsked = [&asked] {
        std::error_code none;
        const std::uintmax_t bytes = fs::file_size(asked, none);
        return none ? std::uintmax_t{0} : bytes / 2;
    };
    const std::string good =
        "echo '{\"owned\":[{\"app_id\":858710,\"name\":\"Gravity Circuit\",\"os\":[\"windows\"]}],"
        "\"updates\":[]}'";
    const Library none = Library::discover(fixture.base / "no-steam-home", {});
    const opensu::library::fumarole::Installs installs{.program = program, .dataDir = data};
    stub(good, "echo '[]'");
    opensu::library::steam::Provider before{none, installs, true, false, kept};
    static_cast<void>(before.list(std::stop_token{}));
    expect(!before.notice() && timesAsked() == 1,
           "an accepted sign-in has nothing to say, and lists games and updates in one");

    stub("exit 75", "exit 75");
    opensu::library::steam::Provider provider{none, installs, true, false, kept};
    const std::vector<Game> games = provider.list(std::stop_token{});
    expect(find(games, "steam:858710") != nullptr && fs::exists(kept),
           "a refused listing keeps the list kept on disk");
    const std::optional<opensu::library::Notice> notice = provider.notice();
    expect(notice && notice->text == opensu::library::fumarole::signInsRefusedWords &&
               !notice->signInAgain,
           "the player is told to try later");
    expect(timesAsked() == 2, "a refused listing asks for no update check");
    const std::optional<std::chrono::seconds> wait = provider.listAgainIn();
    expect(wait && *wait > opensu::library::steam::ownedRetryAfter &&
               *wait <= opensu::library::steam::refusedRetryAfter,
           "it is asked again after the longer wait");
    static_cast<void>(provider.list(std::stop_token{}));
    expect(timesAsked() == 2, "a listing during the wait signs in nowhere");

    const std::string ended =
        "echo '[x] [fumarole:error] Steam has refused this sign-in since then.' >&2; exit 77";
    stub(ended, ended);
    provider.askAnew();
    expect(find(provider.list(std::stop_token{}), "steam:858710") != nullptr && timesAsked() == 3,
           "the player's refresh asks at once, and an ended sign-in keeps the list too");
    const std::optional<opensu::library::Notice> over = provider.notice();
    expect(over && over->signInAgain && over->text == "Steam has refused this sign-in since then.",
           "an ended sign-in is told in fumarole's words, to sign in again");
    const std::optional<opensu::library::SourceListing> listed =
        opensu::library::readProvider(provider, std::stop_token{});
    expect(listed && listed->status.availability == opensu::library::Availability::Ready &&
               listed->status.signInAgain,
           "Steam stays ready and offers the sign-in");
    stub("exit 2", "echo '[]'");
    provider.askAnew();
    static_cast<void>(provider.list(std::stop_token{}));
    const std::optional<opensu::library::Notice> old = provider.notice();
    expect(old && !old->signInAgain &&
               old->text.find("older than this openSU") != std::string::npos &&
               provider.listAgainIn() == opensu::library::steam::ownedRetryAfter,
           "a fumarole without the command is said to be older");
    stub(good, "exit 75");
    provider.askAnew();
    static_cast<void>(provider.list(std::stop_token{}));
    expect(!provider.notice() && !provider.listAgainIn(), "an accepted sign-in ends the wait");

    bool refused = false;
    try {
        static_cast<void>(installs.webLogin());
    } catch (const SignInRefused&) {
        refused = true;
    }
    expect(refused, "a refused web login is told apart from having none");
    Game game;
    game.sourceId = "858710";
    opensu::library::fumarole::launchThrough(game, program, true);
    expect(game.launch.refusals.contains(opensu::library::fumarole::signInsRefusedStatus),
           "a launch knows fumarole's status for it");
}

/// With Steam added through fumarole, the Steam client's installs are listed installed beside the
/// owned games fumarole can install, each once.
void fumaroleOwnedBesideSteam(const Fixture& fixture, const Library& library) {
    const fs::path data = fixture.base / "fumarole-beside";
    const fs::path program = fixture.base / "bin" / "fumarole-beside";
    writeFumarole(program, {},
                  "[{\"app_id\":440,\"name\":\"Team Fortress 2\",\"os\":["
                  "\"windows\"]},{\"app_id\":858710,\"name\":\"Gravity Circuit\",\"os\":["
                  "\"windows\"]}]",
                  {},
                  "[{\"app_id\":440,\"path\":\"" +
                      (fixture.root / "steamapps" / "common" / "Portal 2").string() +
                      "\",\"update\":true},{\"app_id\":999,\"path\":\"" +
                      (fixture.extra / "steamapps" / "common" / "Deep Game").string() +
                      "\",\"update\":false}]");
    opensu::library::steam::Provider provider{
        library, opensu::library::fumarole::Installs{.program = program, .dataDir = data}, false,
        true};
    const std::vector<Game> games = provider.list(std::stop_token{});
    const Game* portal = find(games, "steam:440");
    expect(portal != nullptr && portal->installed &&
               std::ranges::count(games, std::string{"steam:440"}, &Game::id) == 1,
           "a game the Steam client installed is listed once, installed");
    const Game* gravity = find(games, "steam:858710");
    expect(gravity != nullptr && !gravity->installed && gravity->fromFumarole,
           "an owned game only fumarole can install is listed beside it");
    const Game* deep = find(games, "steam:999");
    expect(portal != nullptr && portal->updateAvailable && deep != nullptr &&
               !deep->updateAvailable,
           "fumarole's update check, not the Steam client's records, says what needs an update");
    expect(opensu::library::fumarole::parseUpdates(
               R"([{"app_id":7,"path":"/g","update":true},{"app_id":8},"x"])")
                   .size() == 1,
           "an update check entry without its app, folder and verdict is skipped");
    const std::vector<opensu::library::fumarole::InstallUpdate> started =
        opensu::library::fumarole::parseUpdates(
            R"([{"app_id":7,"path":"/g","update":false,"launch":[{"key":"0","description":""},)"
            R"({"key":"2","description":"Open Settings"}]},{"app_id":8,"path":"/h","update":false,)"
            R"("launch":[{"key":"0","description":""}]}])");
    expect(started.size() == 2 &&
               started[0].routes ==
                   std::vector<opensu::library::StartRoute>{
                       {.label = "Play", .pick = {"--option", "0"}},
                       {.label = "Open Settings", .pick = {"--option", "2"}}} &&
               started[1].routes.empty(),
           "a game's launch options are its ways to start, a single one is none to pick");
}

int main() try {
    Fixture fixture;
    fumaroleOwnedWithoutSteam(fixture);
    fumaroleFailedListKeepsGames(fixture);
    fumaroleRefusedSignInWaits(fixture);

    const Library library = Library::discover(fixture.base / "", {fixture.root});
    expect(library.roots().size() == 1, "one install root discovered");

    // The install root is also library "0", so folder discovery must return it
    // once rather than twice.
    const std::vector<opensu::library::steam::LibraryFolder> folders = library.libraryFolders();
    expect(folders.size() == 2, "two library folders, the root and the extra one");
    int rootCount = 0;
    for (const auto& folder : folders) {
        rootCount += fs::equivalent(folder.path, fixture.root) ? 1 : 0;
    }
    expect(rootCount == 1, "the install root appears once");

    // A temporary manifest Steam left from a write is no install, as Steam itself reads it.
    write(fixture.root / "steamapps" / "appmanifest_555.acf.1699579635.tmp",
          "\"AppState\"\n{\n\t\"appid\"\t\t\"555\"\n\t\"name\"\t\t\"Left Behind\"\n"
          "\t\"installdir\"\t\t\"Left Behind\"\n\t\"StateFlags\"\t\t\"4\"\n}\n");
    write(fixture.root / "steamapps" / "appmanifest_556.acf",
          "\"AppState\"\n{\n\t\"appid\"\t\t\"556\"\n\t\"name\"\t\t\"Deleted By Hand\"\n"
          "\t\"installdir\"\t\t\"Deleted By Hand\"\n\t\"StateFlags\"\t\t\"4\"\n}\n");
    // Steam's uninstall can leave the folder behind with only saves and caches in it.
    write(fixture.root / "steamapps" / "appmanifest_557.acf",
          "\"AppState\"\n{\n\t\"appid\"\t\t\"557\"\n\t\"name\"\t\t\"Left Folder\"\n"
          "\t\"installdir\"\t\t\"Left Folder\"\n\t\"StateFlags\"\t\t\"4\"\n}\n");
    write(fixture.root / "steamapps" / "common" / "Left Folder" / "saves" / "slot1.sav", "save");
    write(fixture.root / "steamapps" / "common" / "Left Folder" / "shadercache.bin", "cache");
    opensu::library::steam::Provider provider{library, {}, true};
    const std::vector<Game> games = provider.list(std::stop_token{});
    const Game* leftFolder = find(games, "steam:557");
    expect(leftFolder != nullptr && !leftFolder->installed,
           "a folder Steam's uninstall left with no program in it is not installed");
    expect(find(games, "steam:555") == nullptr, "a manifest's .tmp from Steam is no install");
    const Game* deleted = find(games, "steam:556");
    expect(deleted != nullptr && !deleted->installed && deleted->installFolder.empty(),
           "a game whose folder was deleted by hand is not installed, whatever its manifest says");

    // Six games: the five manifests in the root that are games, plus the extra
    // library's. The Steam component is not a game.
    expect(games.size() == 6, "six games listed");

    // 620 is mid-update (StateFlags 1026 has UpdateRequired), 440 is up to date.
    expect(library.installed("440") && !library.installed("620") && !library.installed("31337"),
           "installed reads the manifest's flags");
    const auto portalUpdate = library.update("440");
    const auto midUpdate = library.update("620");
    expect(portalUpdate && !portalUpdate->pending && portalUpdate->result == 0 && midUpdate &&
               midUpdate->pending && !library.update("31337"),
           "and so does the app's update");
    expect(find(games, "steam:2805730") == nullptr, "a Steam component is not listed");

    const Game* portal = find(games, "steam:440");
    expect(portal != nullptr, "Portal 2 listed");
    expect(portal->installed, "Portal 2 is installed");
    expect(portal->title == "Portal 2", "Portal 2 named");
    expect(portal->playtimeMinutes == 145, "playtime read from the user profile");
    expect(portal->favourite, "favourite read from the user profile");
    const Game* updating = find(games, "steam:620");
    expect(updating != nullptr && updating->favourite,
           "favourite read from the cloud storage's Favorites collection");
    expect(portal->lastPlayed.has_value(), "last played read");
    expect(portal->launch.program == "steam", "launch program");
    expect(portal->launch.args.size() == 2 && portal->launch.args[0] == "-applaunch" &&
               portal->launch.args[1] == "440",
           "launch args");
    expect(portal->processHint == opensu::library::steam::processHint("440", "Portal 2"),
           "process hint is this OS's mark of the app and its install folder");
    expect(!portal->artwork.empty() && fs::exists(portal->artwork),
           "modern portrait artwork found");
    expect(!portal->artworkWide.empty() && fs::exists(portal->artworkWide),
           "modern landscape artwork found");
    expect(portal->logo.filename() == "logo.png", "and the logo beside it");

    const Game* missing = find(games, "steam:620");
    expect(missing != nullptr, "known-but-absent game listed");
    expect(!missing->installed, "absent directory means not installed");
    expect(!missing->artwork.empty(), "legacy grid artwork found");

    const Game* hashed = find(games, "steam:777");
    expect(hashed != nullptr && hashed->artwork.filename() == "library_600x900.jpg" &&
               hashed->artworkWide.filename() == "library_hero.jpg",
           "artwork in the cache's hashed folders is found");

    const Game* deep = find(games, "steam:999");
    expect(deep != nullptr, "game from the extra library listed");
    expect(deep->installed && deep->updateAvailable,
           "an installed game whose manifest says an update is required has one pending");
    expect(!portal->updateAvailable && !hashed->updateAvailable,
           "a fully installed game with no update required has none");
    expect(!missing->updateAvailable, "a game that is not installed has no update");
    expect(deep->artwork.empty(), "a game with no artwork reports none");

    // The install root is listed as library 0, so nothing may appear twice.
    int seen = 0;
    for (const Game& game : games) {
        seen += game.id == "steam:440" ? 1 : 0;
    }
    expect(seen == 1, "the install root is not read twice");

    // A root that does not exist is not an install.
    const Library missingRoot = Library::discover(fixture.base, {fixture.base / "nope"});
    expect(missingRoot.roots().empty(), "a missing root is not an install root");

    fumaroleInstallsAreSteamGames(fixture, library);
    fumaroleOwnedBesideSteam(fixture, library);
    std::printf("steam: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}