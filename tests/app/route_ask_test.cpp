// A game its store starts in several ways: asked once before it starts, and not again where the
// player keeps the way.
#include "app/route_ask.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace app = opensu::app;
namespace library = opensu::library;
namespace settings = opensu::settings;
using opensu::test::expect;
using Words = std::vector<std::string>;

library::Game spire() {
    library::Game game;
    game.id = "steam:646570";
    game.title = "Slay the Spire";
    game.source = library::Source::Steam;
    game.fromFumarole = true;
    game.launch.args = {"launch", "646570"};
    game.routes = {{.label = "Play", .pick = {"--option", "0"}},
                   {.label = "Play With Mods", .pick = {"--option", "1"}}};
    return game;
}

struct Rig {
    app::GameSettings gameSettings;
    app::LaunchMailbox mailbox;
    std::vector<Words> played;
    app::RouteAsk asks{gameSettings, mailbox,
                       [this](const library::Game& game, const app::LaunchRequest&) {
                           played.push_back(game.launch.args);
                       }};

    explicit Rig(const std::filesystem::path& dir)
        : gameSettings{settings::GameSettingsStore{dir / "game-settings.json"},
                       dir / "game-settings.json", [](const std::string&) {
                       }} {
    }

    void answer(const std::string& value) {
        asks.service();
        mailbox.answer(spire().id, {.value = value});
        asks.service();
    }
};

void aStartWaitsForTheAnswer(const std::filesystem::path& dir) {
    Rig rig{dir};
    library::Game game = spire();
    expect(rig.asks.begin(game, {}), "the start is held");
    rig.answer("1");
    expect(rig.played == std::vector<Words>{{"launch", "646570", "--option", "1"}},
           "and goes on the way picked");
    expect(rig.asks.begin(game, {}), "the next one asks again");
    rig.asks.service();
    rig.mailbox.answer(game.id, {});
    rig.asks.service();
    expect(!rig.asks.waiting() && rig.played.size() == 1, "cancelled, nothing starts");
}

void aKeptWayIsNotAskedAgain(const std::filesystem::path& dir) {
    Rig rig{dir};
    library::Game game = spire();
    expect(rig.asks.begin(game, {}), "the start is held");
    rig.answer(app::RouteAsk::always);
    expect(rig.played.empty(), "keeping the way still asks which");
    rig.answer("0");
    expect(rig.played.size() == 1, "then it starts");

    library::Game again = spire();
    expect(!rig.asks.begin(again, {}) &&
               again.launch.args == Words{"launch", "646570", "--option", "0"},
           "the next Play starts that way unasked");
    library::Game changed = spire();
    std::swap(changed.routes[0].label, changed.routes[1].label);
    expect(rig.asks.begin(changed, {}), "a way the store changed since is asked again");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "route-ask"};
    std::filesystem::create_directories(scratch.path() / "waits");
    std::filesystem::create_directories(scratch.path() / "kept");
    aStartWaitsForTheAnswer(scratch.path() / "waits");
    aKeptWayIsNotAskedAgain(scratch.path() / "kept");
    std::printf("route_ask: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
