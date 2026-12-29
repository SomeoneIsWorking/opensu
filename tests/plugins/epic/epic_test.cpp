// The Epic plugin's sign-in and list of games against a made-up Epic on loopback.
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "plugins/epic/cloud_saves.hpp"
#include "plugins/epic/download.hpp"
#include "plugins/epic/game_start.hpp"
#include "plugins/epic/installs.hpp"
#include "plugins/epic/owned_games.hpp"
#include "plugins/epic/session.hpp"
#include "support/epic_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu::epic;
using opensu::test::EpicServer;
using opensu::test::expect;

struct Fixture {
    explicit Fixture(const fs::path& dir)
        : folder{dir}, session{hosts, web, dir / "sign-in.json"},
          owned{hosts, web, session, dir / "catalog.json"} {
        fs::create_directories(dir);
    }

    [[nodiscard]] std::vector<std::string> titles() const {
        std::vector<std::string> all;
        for (const OwnedGame& game : owned.ask({}, [](std::size_t, std::size_t) {
             })) {
            all.push_back(game.entry.title);
        }
        return all;
    }

    fs::path folder;
    EpicServer server;
    Hosts hosts{server.hosts()};
    opensu::net::WebClient web;
    Session session;
    OwnedGames owned;
};

/// The words of the SignedOut that `work` ends in; empty when it ends otherwise.
std::string signedOut(const std::function<void()>& work) {
    try {
        work();
    } catch (const SignedOut& out) {
        return out.what();
    }
    return {};
}

void signingIn(const fs::path& dir) {
    const Fixture fixture{dir};
    expect(!signedOut([&] {
                static_cast<void>(fixture.titles());
            }).empty(),
           "without a sign-in the player is asked for one");
    expect(Session::codeIn(R"({"authorizationCode":"abc"})") == "abc" &&
               !Session::codeIn(R"({"authorizationCode":null})") && !Session::codeIn("<html>"),
           "the code is read from the page's text");
    expect(signedOut([&] {
               static_cast<void>(fixture.session.signIn({}, "wrong"));
           }).find("that is not a code") != std::string::npos,
           "a refused code comes with Epic's words");
    expect(fixture.session.signIn({}, EpicServer::code) == "MadeUpPlayer",
           "a sign-in says whose it is");
#ifndef _WIN32
    // A Windows user's data folder is theirs alone already.
    const fs::perms open = fs::status(dir / "sign-in.json").permissions();
    expect((open & (fs::perms::group_all | fs::perms::others_all)) == fs::perms::none,
           "only the player can read the sign-in kept");
#endif
    fixture.session.signOut({});
    expect(!fs::exists(dir / "sign-in.json") && !signedOut([&] {
                                                     static_cast<void>(fixture.session.header({}));
                                                 }).empty(),
           "a sign-out forgets it");
}

void renewing(const fs::path& dir) {
    Fixture fixture{dir};
    fixture.server.grantFor(1);
    static_cast<void>(fixture.session.signIn({}, EpicServer::code));
    fixture.server.grantFor(28800);
    {
        // Several runs of the plugin at once.
        std::vector<std::jthread> runs;
        runs.reserve(4);
        for (int run = 0; run < 4; ++run) {
            runs.emplace_back([&fixture] {
                const Session session{fixture.hosts, fixture.web, fixture.folder / "sign-in.json"};
                expect(session.header({}) == "Authorization: bearer ACCESS-2",
                       "each gets the renewed sign-in");
            });
        }
    }
    expect(fixture.server.granted() == 2, "one of several runs renews a sign-in that ran out");
    fixture.server.endSignIns();
    expect(!signedOut([&] {
                static_cast<void>(fixture.titles());
            }).empty(),
           "a sign-in Epic ended asks for a new one");
}

void listing(const fs::path& dir) {
    Fixture fixture{dir};
    static_cast<void>(fixture.session.signIn({}, EpicServer::code));
    fixture.server.failCatalog(1);
    bool failed = false;
    try {
        static_cast<void>(fixture.titles());
    } catch (const std::runtime_error&) {
        failed = true;
    }
    expect(failed, "a list that would lack games is not given");
    expect(fixture.titles() == std::vector<std::string>{"Lantern Keep", "Tidewater"},
           "the games are listed, without add-ons, tools, engine content and other launchers'");
    const int asked = fixture.server.catalogAsked();
    expect(asked == 6, "what came before the failure is not asked for again");
    static_cast<void>(fixture.titles());
    expect(fixture.server.catalogAsked() == asked, "what the catalogue said is kept");
    fixture.server.release("Tidewater", "2.4");
    static_cast<void>(fixture.titles());
    expect(fixture.server.catalogAsked() == asked + 1, "and asked for again with a new build");
    const std::vector<OwnedGame> games = fixture.owned.ask({}, [](std::size_t, std::size_t) {
    });
    expect(games.front().asset.app == "Lantern" &&
               games.front().entry.developer == "Made Up Games" &&
               games.front().entry.cover == "https://example.invalid/Lantern%20tall.png" &&
               games.front().entry.wide == "https://example.invalid/Lantern.png",
           "a game has its maker and its pictures");
}

std::string slurp(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}

/// `size` bytes that differ by `seed`, no chunk like another.
std::string bytes(std::size_t size, unsigned seed) {
    std::string text;
    while (text.size() < size) {
        seed = seed * 1103515245U + 12345U;
        text.push_back(static_cast<char>(seed >> 16U));
    }
    return text;
}

void downloading(const fs::path& dir) {
    Fixture fixture{dir};
    static_cast<void>(fixture.session.signIn({}, EpicServer::code));
    const Download download{fixture.hosts, fixture.web, fixture.session};
    const Installs installs{dir};
    const std::string big = bytes(4500, 1);
    const auto bring = [&](const fs::path& folder) {
        const std::vector<OwnedGame> games = fixture.owned.ask({}, [](std::size_t, std::size_t) {
        });
        return download.into({}, games.front().asset, folder, installs.filesOf("Lantern"),
                             [](std::uint64_t, std::uint64_t) {
                             });
    };
    const fs::path folder = installs.folderFor("Lantern", "Lantern: Keep?");
    expect(folder == dir / "games" / "Lantern Keep", "a game's folder has its title");
    fixture.server.release("Lantern", "1.0",
                           {{"Bin/Lantern.exe", "the program"},
                            {"Content/big.pak", big},
                            {"old.txt", "goes away"},
                            {"empty.txt", ""}});
    fixture.server.damage(1);
    const Manifest one = bring(folder);
    expect(one.program == "Bin/Lantern.exe" && slurp(folder / one.program) == "the program" &&
               slurp(folder / "Content/big.pak") == big && fs::exists(folder / "empty.txt"),
           "the files are whole, also after a damaged part");
    static_cast<void>(fixture.server.chunksSent());

    std::ofstream{folder / "mine.sav"} << "the player's";
    std::string changed = big;
    changed[2500] = static_cast<char>(changed[2500] + 1);
    fixture.server.release(
        "Lantern", "1.1",
        {{"Bin/Lantern.exe", "the program"}, {"Content/big.pak", changed}, {"empty.txt", ""}});
    static_cast<void>(bring(folder));
    expect(slurp(folder / "Content/big.pak") == changed && !fs::exists(folder / "old.txt"),
           "an update brings the new build");
    expect(fixture.server.chunksSent() == 1, "by the part that changed alone");

    installs.keep("Lantern", {.title = "Lantern Keep",
                              .build = "1.1",
                              .folder = folder,
                              .program = one.program,
                              .arguments = one.arguments,
                              .windows = true});
    const Installed kept = opensu::test::need(installs.find("Lantern"), "the install is noted");
    expect(kept.folder == folder && kept.build == "1.1" && kept.windows,
           "with its folder and build");
    expect(installs.folderFor("Other", "Lantern Keep") == dir / "games" / "Other",
           "another game of the title gets a folder of its own");
    const std::vector<std::string> args =
        argumentsOf("Lantern", kept, fixture.session.player(), fixture.session.gameCode({}));
    expect(args.size() == 11 && args[0] == "-made-up" && args[1] == "two words" &&
               args[3] == "-AUTH_PASSWORD=GAME-CODE" && args[9] == "-epicuserid=made-up-id",
           "it starts with its build's arguments and signed in");

    opensu::content::clear(folder, installs.filesOf("Lantern"));
    installs.forget("Lantern");
    expect(!fs::exists(folder / "Bin") && !fs::exists(folder / "Content") &&
               slurp(folder / "mine.sav") == "the player's" && installs.all().empty(),
           "an uninstall leaves only what the build did not bring");
}

/// Whether `work` ends in an error.
bool fails(const std::function<void()>& work) {
    try {
        work();
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}

void savePlaces(const fs::path& dir) {
    opensu::epic::UserFolders user = opensu::epic::UserFolders::inPrefix(dir / "user");
    const auto of = [&dir, &user](const std::string& folder) {
        return saveFolder({.folder = folder, .only = {}, .never = {}}, dir / "game", user, "ME");
    };
    expect(of("{AppData}/Studio/{EpicID}/Saves") == dir / "user/AppData/Local/Studio/ME/Saves" &&
               of("{InstallDir}\\Saves") == dir / "game/Saves" &&
               of("{AppData}/../LocalLow/Studio") == dir / "user/AppData/LocalLow/Studio",
           "the catalogue's names of folders are those of the game's Windows");
    expect(fails([&] {
               static_cast<void>(of("{UserDir}/../../../elsewhere"));
           }) &&
               fails([&] {
                   static_cast<void>(of("/etc"));
               }) &&
               fails([&] {
                   static_cast<void>(of("{Unheard}/Saves"));
               }),
           "one outside of the game and its user's folder is refused");
    user.documents = dir / "other disk";
    expect(of("{UserDir}/Studio") == dir / "other disk/Studio" && fails([&] {
               static_cast<void>(of("{UserDir}/../user/Studio"));
           }),
           "a Documents folder the player moved is where the saves are");
    const SaveRules rules{.folder = {}, .only = {"*.sav", "Profiles/"}, .never = {"*_auto.sav"}};
    expect(isSave(rules, "one.sav") && isSave(rules, "Profiles/a.txt") &&
               !isSave(rules, "one_auto.sav") && !isSave(rules, "log.txt"),
           "only what the catalogue calls a save is one");
}

void cloudSaves(const fs::path& dir) {
    Fixture fixture{dir};
    static_cast<void>(fixture.session.signIn({}, EpicServer::code));
    const CloudSaves cloud{fixture.hosts, fixture.web, fixture.session};
    const auto quiet = [](std::size_t, std::size_t) {
    };
    const SaveRules rules{.folder = "{AppData}/Lantern", .only = {"*.sav"}, .never = {}};
    const SavePlace here{.app = "Lantern", .folder = dir / "here", .rules = rules};
    const SavePlace there{.app = "Lantern", .folder = dir / "there", .rules = rules};
    expect(cloud.newest({}, "Lantern").name.empty(), "the cloud begins without any");
    expect(fails([&] {
               static_cast<void>(cloud.give({}, here, "", quiet));
           }) &&
               fixture.server.cloud().empty(),
           "no saves are not given as an empty set");

    // More than one chunk of a megabyte, and one that has nothing in it.
    const std::string big = bytes(2'500'000, 7);
    write(here.folder / "Deep/big.sav", big);
    write(here.folder / "small.sav", "small");
    write(here.folder / "none.sav", "");
    write(here.folder / "log.txt", "no save");
    const CloudSaves::Set given = cloud.give({}, here, "", quiet);
    expect(cloud.newest({}, "Lantern").name == given.name && CloudSaves::madeAt(given.name) > 0,
           "what was given is the cloud's newest set, named by when it was made");

    write(there.folder / "old.sav", "goes away");
    write(there.folder / "mine.txt", "stays");
    cloud.take({}, there, given.name, quiet);
    expect(slurp(there.folder / "Deep/big.sav") == big &&
               slurp(there.folder / "small.sav") == "small" &&
               fs::exists(there.folder / "none.sav") && !fs::exists(there.folder / "log.txt"),
           "another device gets the same saves");
    expect(!fs::exists(there.folder / "old.sav") && fs::exists(there.folder / "mine.txt"),
           "in place of its own, and nothing else is touched");

    const std::map<std::string, std::string> before = fixture.server.cloud();
    const CloudSaves::Set again = cloud.give({}, there, given.name, quiet);
    expect(again.name != given.name, "a set of the same time gets a name of its own");
    for (const auto& [name, saved] : before) {
        expect(fixture.server.cloud().at(name) == saved, "and no set that is there is changed");
    }

    expect(fails([&] {
               static_cast<void>(cloud.give({}, here, given.name, quiet));
           }) &&
               cloud.newest({}, "Lantern").name == again.name,
           "saves another device gave meanwhile stay the newest");

    for (const auto& [name, saved] : fixture.server.cloud()) {
        if (name.find("/manifests/") == std::string::npos) {
            fixture.server.damageCloud(name);
        }
    }
    write(there.folder / "small.sav", "played on");
    expect(fails([&] {
               cloud.take({}, there, given.name, quiet);
           }) &&
               slurp(there.folder / "small.sav") == "played on" &&
               slurp(there.folder / "Deep/big.sav") == big,
           "a damaged set replaces nothing");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "epic-plugin"};
    signingIn(scratch.path() / "sign-in");
    renewing(scratch.path() / "renew");
    listing(scratch.path() / "list");
    downloading(scratch.path() / "download");
    savePlaces(scratch.path() / "places");
    cloudSaves(scratch.path() / "cloud");
    std::puts("epic_plugin: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
