// The player signed in to and out of the Epic plugin, with a made-up Epic behind it: the page it
// asks for, the games that follow, and what a page the player leaves or a wrong code costs.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "library/store_builds.hpp"
#include "net/web_client.hpp"
#include "plugin/program/programs.hpp"
#include "plugin_account_job.hpp"
#include "plugin_cloud.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;
using namespace opensu::app;
using opensu::library::Game;
using opensu::plugin::program::Question;
using opensu::test::expect;
using opensu::test::need;
using Phase = InstallJob::Phase;
using Task = PluginAccountJob::Task;

class Rig {
  public:
    explicit Rig(const fs::path& dir) {
        fs::create_directories(dir);
        programs_.turnOn({.id = "epic",
                          .name = "Epic Games",
                          .store = "epic",
                          .setup = {.id = "epic",
                                    .program = OPENSU_EPIC_STAND_IN,
                                    .args = {dir.string()},
                                    .capabilities = {"library", "install", "resume", "place",
                                                     "launch", "account", "share_account", "claim",
                                                     "achievements", "cloud_saves"}}});
    }

    void begin(Task task) {
        const opensu::library::Source source = need(programs_.sourceOf("epic"), "a source");
        expect(source == opensu::library::Source::Epic, "its games are Epic's, by their old ids");
        expect(job_.begin(source, programs_.clientOf(source), task), "it starts");
    }
    void claim() {
        const opensu::library::Source source =
            need(programs_.claimsIn(opensu::library::Source::Epic), "who claims in Epic's store");
        expect(!programs_.claimsIn(opensu::library::Source::Gog), "and nobody in GOG's");
        expect(job_.claim(source, programs_.clientOf(source),
                          {.id = "moor-offer", .space = "giveaway", .title = "The Long Moor"}),
               "it starts");
    }
    /// Takes the job's news until it stands at `phase`, and gives where it stands.
    InstallJob::Status reach(Phase phase) {
        const auto until = std::chrono::steady_clock::now() + 20s;
        while (std::chrono::steady_clock::now() < until) {
            static_cast<void>(job_.take());
            if (const auto status = job_.status(); status && status->phase == phase) {
                // The last report still has to be taken for the job to be over.
                static_cast<void>(job_.take());
                return *status;
            }
            std::this_thread::sleep_for(2ms);
        }
        opensu::test::fail("the job gets there in time");
    }
    [[nodiscard]] PluginAccountJob& job() noexcept {
        return job_;
    }

    void signIn() {
        begin(Task::SignIn);
        reach(Phase::Question);
        job_.answer(R"({"authorizationCode":"0123456789abcdef"})");
        reach(Phase::Done);
    }

    /// The titles listed, and whether the plugin says that a sign-in is missing.
    struct Listed {
        std::vector<std::string> titles;
        bool signInAgain{false};
    };
    [[nodiscard]] Listed listed() const {
        const auto provider = std::move(programs_.providers().front());
        Listed out;
        for (const Game& game : provider->list({})) {
            out.titles.push_back(game.title);
        }
        const auto notice = provider->notice();
        out.signInAgain = notice && notice->signInAgain;
        return out;
    }

    [[nodiscard]] std::shared_ptr<const opensu::plugin::program::Client> client() const {
        return programs_.clientOf(need(programs_.sourceOf("epic"), "a source"));
    }
    [[nodiscard]] Game first() const {
        const auto provider = std::move(programs_.providers().front());
        return provider->list({}).front();
    }

  private:
    opensu::plugin::program::Programs programs_;
    PluginAccountJob job_;
};

bool never() {
    return false;
}

void inAndOut(const fs::path& dir) {
    Rig rig{dir};
    expect(rig.listed().titles.empty() && rig.listed().signInAgain,
           "without a sign-in there are no games and one is asked for");
    rig.begin(Task::SignIn);
    const Question page = need(rig.reach(Phase::Question).question, "it asks");
    expect(page.kind == Question::Kind::Page && page.content &&
               page.address.find("/id/login?redirectUrl=") != std::string::npos &&
               page.end.ends_with("/id/api/redirect"),
           "for the page to sign in on");
    rig.job().answer(R"({"authorizationCode":"0123456789abcdef"})");
    expect(rig.reach(Phase::Done).line == "Signed in to Epic Games as MadeUpPlayer",
           "the player is told who they are");
    expect(rig.listed().titles == std::vector<std::string>{"Lantern Keep", "Tidewater"} &&
               !rig.listed().signInAgain,
           "their games are listed");
    expect(!rig.first().installed && rig.first().unavailable.empty(), "none is installed yet");
    static_cast<void>(rig.client()->install("Lantern", {}, never));
    const Game lantern = rig.first();
    expect(lantern.installed && lantern.windowsInstall &&
               lantern.installFolder == dir / "games" / "Lantern Keep" &&
               lantern.launch.ask(never).program ==
                   (lantern.installFolder / "Lantern.exe").string(),
           "an installed one is a Windows game in its own folder");
    static_cast<void>(rig.client()->uninstall("Lantern", {}, never));
    expect(!rig.first().installed && !fs::exists(lantern.installFolder),
           "and an uninstall takes it away");
    rig.begin(Task::SignOut);
    rig.reach(Phase::Done);
    expect(rig.listed().titles.empty() && rig.listed().signInAgain, "a sign-out takes them away");
}

void notSignedIn(const fs::path& dir) {
    Rig rig{dir};
    rig.begin(Task::SignIn);
    rig.reach(Phase::Question);
    rig.job().cancel();
    rig.reach(Phase::Cancelled);
    rig.begin(Task::SignIn);
    rig.reach(Phase::Question);
    rig.job().answer("<html>Sorry</html>");
    expect(rig.reach(Phase::Failed).failure == "Couldn't sign in to Epic Games. Epic didn't finish "
                                               "the sign-in. Try it again.",
           "a page without a code fails in the plugin's words");
    expect(rig.listed().signInAgain, "and nobody is signed in");
}

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file} << text;
}

void takenOver(const fs::path& dir) {
    const fs::path game = dir / "Games" / "LanternKeep";
    write(dir / "legendary" / "installed.json",
          R"({"Lantern":{"title":"Lantern Keep","version":"0.9","platform":"Windows",)"
          R"("executable":"Lantern.exe","install_path":")" +
              game.generic_string() + R"("}})");
    write(game / "Lantern.exe", "the build before");
    write(game / "mine.sav", "the player's");
    Rig rig{dir};
    expect(rig.listed().titles == std::vector<std::string>{"Lantern Keep"} &&
               rig.listed().signInAgain && rig.first().installFolder == game,
           "a game legendary installed is there before the sign-in, in its folder");
    expect(fs::path{rig.first().launch.ask(never).program} == game / "Lantern.exe", "and starts");
    rig.signIn();
    expect(rig.listed().titles.size() == 2 && !rig.listed().signInAgain && rig.first().installed &&
               rig.first().updateAvailable,
           "with the sign-in it is the account's game, and has its update");
    static_cast<void>(rig.client()->uninstall("Lantern", {}, never));
    expect(!fs::exists(game / "Lantern.exe") && fs::exists(game / "mine.sav") &&
               !rig.first().installed,
           "an uninstall leaves the save, and it is not taken over again");
}

void placed(const fs::path& dir) {
    Rig rig{dir};
    rig.signIn();
    const fs::path game = dir / "chosen" / "Lantern Keep";
    const fs::path inTheWay = game / "Content" / "Cellar.pak" / "mine.txt";
    write(inTheWay, "the player's");
    const auto install = [&rig](const opensu::plugin::program::Place& place) {
        try {
            static_cast<void>(rig.client()->install("Lantern", {}, never, place));
            return true;
        } catch (const opensu::plugin::program::Refused&) {
            return false;
        }
    };
    expect(!install({.into = dir / "chosen"}) && fs::exists(game / "Lantern.exe") &&
               !rig.first().installed,
           "an install that ended half way is no game");
    rig.client()->discard("Lantern");
    expect(!fs::exists(game / "Lantern.exe") && fs::exists(inTheWay),
           "called off, what it brought goes");
    expect(!install({.into = dir / "chosen"}), "it is still in the way");
    fs::remove(inTheWay);
    fs::remove(inTheWay.parent_path());
    expect(install({}) && rig.first().installFolder == game &&
               fs::file_size(game / "Content" / "Cellar.pak") == 90'000,
           "the next install goes on in the folder it began in, with the add-on");
    static_cast<void>(rig.client()->uninstall("Lantern", {}, never));
    expect(!fs::exists(game), "an uninstall takes the add-on too");

    write(dir / "copy" / "Lantern.exe", "a made-up program");
    expect(install({.copy = dir / "copy"}) && rig.first().installFolder == dir / "copy" &&
               fs::exists(dir / "copy" / "Content" / "Keep.pak"),
           "a copy on the disk is taken over where it is, and made whole");
}

/// The sign-in legendary keeps in `folder`, whose part that needs no renewing lasts until `until`.
void legendarySignIn(const fs::path& folder, const std::string& until) {
    write(folder / "user.json", R"({"displayName":"MadeUpPlayer","access_token":"OTHERS",)"
                                R"("refresh_token":"OTHERS-REFRESH","expires_at":")" +
                                    until +
                                    R"(","refresh_expires_at":"2099-01-01T00:00:00.000Z"})");
}

void othersSignIn(const fs::path& dir) {
    Rig rig{dir};
    legendarySignIn(dir / "heroic", "2099-01-01T00:00:00.000Z");
    rig.begin(Task::SignIn);
    const Question which = need(rig.reach(Phase::Question).question, "it asks");
    expect(which.kind == Question::Kind::Choice && which.choices.size() == 2 &&
               which.choices[0].label == "Go on as MadeUpPlayer, from Heroic",
           "a sign-in Heroic has is offered");
    rig.job().answer(which.choices[0].id);
    expect(rig.reach(Phase::Done).line == "Signed in to Epic Games as MadeUpPlayer" &&
               rig.listed().titles.size() == 2,
           "and is all it takes");

    // The made-up Epic takes no sign-in it did not give, so this one has run out for good.
    legendarySignIn(dir / "heroic", "2001-01-01T00:00:00.000Z");
    rig.begin(Task::SignIn);
    rig.reach(Phase::Question);
    rig.job().answer(which.choices[0].id);
    std::this_thread::sleep_for(50ms);
    expect(need(rig.reach(Phase::Question).question, "it asks").kind == Question::Kind::Page,
           "one Epic refuses leaves the player with Epic's page");
    rig.job().cancel();
    rig.reach(Phase::Cancelled);
}

void sharedSignIn(const fs::path& dir) {
    Rig rig{dir / "one"};
    rig.signIn();
    const std::string code = rig.client()->shareSignIn(never);
    Rig other{dir / "other"};
    expect(other.client()->signInShared(code, never) == "MadeUpPlayer" &&
               other.listed().titles.size() == 2 && rig.listed().titles.size() == 2,
           "another openSU signs in with the code of the first, which stays signed in");
}

void online(const fs::path& dir) {
    Rig rig{dir};
    rig.signIn();
    static_cast<void>(rig.client()->install("Lantern", {}, never));
    expect(rig.first().cloudSaves, "a game whose saves the cloud keeps says so");
    const std::vector<opensu::achievements::Achievement> list =
        rig.client()->achievements("Lantern", never);
    expect(list.size() == 2 && list[0].title == "Winner" && list[0].unlocked == 1767323045 &&
               list[1].secret && !list[1].unlocked,
           "its achievements come with what is unlocked and what is secret");
}

/// Where Windows games run under Wine: on Windows the saves are in the player's own folders, which
/// a test leaves alone.
void cloudUnderWine(const fs::path& dir) {
    Rig rig{dir};
    rig.signIn();
    static_cast<void>(rig.client()->install("Lantern", {}, never));
    Game game = rig.first();
    PluginCloud cloud{game.source};
    expect(!cloud.serves(game), "while the plugin is off its cloud is not asked");
    cloud.use(rig.client());
    std::string error;
    game.winePrefix = dir / "prefix";
    expect(cloud.serves(game) && !cloud.look({}, game, error) && !error.empty(),
           "a game that never started has no place for saves yet");
    const fs::path user = dir / "prefix" / "drive_c" / "users" / "steamuser";
    const fs::path saves = user / "AppData" / "Local" / "Lantern" / "made-up-id";
    write(saves / "one.sav", "played");
    const auto before = need(cloud.look({}, game, error), "its saves are looked for");
    expect(before.folders.size() == 1 && before.folders.front().folder == saves &&
               before.cloud.mark.empty(),
           "they are found in the prefix, and none in the cloud");
    const auto given = need(cloud.give({}, game, before, error), "they are given to the cloud");
    const auto after = need(cloud.look({}, game, error), "and looked for again");
    expect(!given.mark.empty() && given.modified > 0 && after.cloud.mark == given.mark,
           "which has them then");
    fs::create_directories(dir / "copy");
    write(saves / "one.sav", "lost");
    expect(cloud.copy({}, game, after, dir / "copy", error) &&
               fs::file_size(dir / "copy" / "one.sav") == 6 &&
               fs::file_size(saves / "one.sav") == 4,
           "a copy of the cloud's leaves those here alone");
    expect(!cloud.give({}, game, before, error) &&
               need(cloud.look({}, game, error), "looked for").cloud.mark == given.mark,
           "nothing is given over saves nobody here has seen");
    expect(need(cloud.take({}, game, after, error), "they are taken from it").mark == given.mark &&
               fs::file_size(saves / "one.sav") == 6,
           "and are here again");
}

void claiming(const fs::path& dir) {
    Rig rig{dir};
    rig.claim();
    expect(need(rig.reach(Phase::Question).question, "it asks").end.ends_with("/id/api/redirect"),
           "who is not signed in signs in first");
    rig.job().answer(R"({"authorizationCode":"0123456789abcdef"})");
    std::this_thread::sleep_for(50ms);
    const Question order = need(rig.reach(Phase::Question).question, "it asks");
    expect(order.address.find("/id/exchange?exchangeCode=GAME-CODE&redirectUrl=") !=
                   std::string::npos &&
               order.address.find("offers%3D1-giveaway-moor-offer") != std::string::npos &&
               order.end.empty(),
           "then the order opens, signed in, until the player closes it");
    rig.job().answer({});
    expect(rig.reach(Phase::Done).line == "The Long Moor isn't in your Epic Games library.",
           "an order not placed is no claim");
    rig.claim();
    const std::string address = need(rig.reach(Phase::Question).question, "it asks").address;
    const opensu::net::WebClient web;
    static_cast<void>(web.get({}, address.substr(0, address.find("/id/")) + "/ordered", {}));
    rig.job().answer({});
    expect(rig.reach(Phase::Done).line == "The Long Moor is yours. It is in your library.",
           "one placed is told");
    expect(std::ranges::count(rig.listed().titles, "The Long Moor") == 1, "and listed");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "plugin-accounts"};
    inAndOut(scratch.path() / "in-and-out");
    notSignedIn(scratch.path() / "not-signed-in");
    takenOver(scratch.path() / "taken-over");
    placed(scratch.path() / "placed");
    othersSignIn(scratch.path() / "others");
    sharedSignIn(scratch.path() / "shared");
    online(scratch.path() / "online");
    if (!opensu::library::windowsBuildsNative) {
        cloudUnderWine(scratch.path() / "cloud");
    }
    claiming(scratch.path() / "claiming");
    std::printf("plugin accounts: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
