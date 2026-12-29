// The player signed in to and out of the Epic plugin, with a made-up Epic behind it: the page it
// asks for, the games that follow, and what a page the player leaves or a wrong code costs.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "net/web_client.hpp"
#include "plugin/program/programs.hpp"
#include "plugin_account_job.hpp"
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
        programs_.turnOn(
            {.id = "epic",
             .name = "Epic Games",
             .store = "epic",
             .setup = {.id = "epic",
                       .program = OPENSU_EPIC_STAND_IN,
                       .args = {dir.string()},
                       .capabilities = {"library", "install", "launch", "account", "claim"}}});
    }

    void begin(Task task) {
        const opensu::library::Source source = need(programs_.sourceOf("epic"), "a source");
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
    const auto never = [] {
        return false;
    };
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
    claiming(scratch.path() / "claiming");
    std::printf("plugin accounts: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
