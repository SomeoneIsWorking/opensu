// A fan port's options and quick saves in openSU, with the SDK's example port as the game.
#include "port_session.hpp"

#include <algorithm>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "support/running_port.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/game_details.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using test::expect;
using test::waitUntil;

struct Rig {
    explicit Rig(const fs::path& dir)
        : data{dir / "game"}, ports{dir, dir / "ports", [this](const std::string& text, bool) {
                                        said.push_back(text);
                                    }} {
        game.id = "own:7";
        game.title = "Crossing";
        game.portName = "Revamped";
    }

    /// Starts the game and waits until it told of itself.
    void start() {
        const std::string named = ports.begin(game).value();
        running.emplace(data, named.substr(named.find('=') + 1));
        waitUntil("the port is there", [this] {
            ports.service();
            return ports.saves(game).has_value();
        });
    }
    void close() {
        running.reset();
        ports.ended(game);
    }
    [[nodiscard]] ui::SettingsRow row(const std::string& option) const {
        const ui::SettingsCategory page =
            test::need(ports.rowsOf(game), "the game shows its options");
        const auto found = std::ranges::find(
            page.rows, ui::copyRowId(game.id, "port.option:" + option), &ui::SettingsRow::id);
        expect(found != page.rows.end(), (option + " is among them").c_str());
        return *found;
    }

    fs::path data;
    std::vector<std::string> said;
    app::PortSession ports;
    library::Game game;
    std::optional<test::RunningPort> running;
};

void aChangeMadeWhileClosedReachesThePort(const fs::path& dir) {
    Rig rig{dir};
    expect(!rig.ports.rowsOf(rig.game), "a game that never told of any has no options");
    rig.start();
    rig.ports.step(rig.game, "port.option:colour", 1);
    waitUntil("the running port takes a choice", [&rig] {
        return rig.row("colour").value == "Sand";
    });
    rig.ports.service();
    rig.close();
    expect(rig.row("colour").value == "Sand", "closed, it shows what the port last gave");
    rig.ports.setLevel(rig.game, "port.option:speed", 150);
    rig.ports.step(rig.game, "port.option:colour", 1);
    expect(rig.row("speed").level == 150 && rig.row("colour").value == "Leaf",
           "and what is changed meanwhile");

    Rig later{dir};
    expect(later.row("speed").level == 150, "which another run of " OPENSU_DISPLAY_NAME " knows");
    later.start();
    expect(later.row("speed").level == 150 && later.row("colour").value == "Leaf",
           "the port starts with it");
    later.close();
    later.start();
    expect(later.row("speed").level == 150, "and keeps it itself");
}

void savesAreToldToThePlayer(const fs::path& dir) {
    Rig rig{dir};
    using Act = app::PortSession::Act;
    expect(!rig.ports.act(rig.game, Act::Save), "a game that does not run saves nothing");
    rig.start();
    const auto toldAfter = [&rig](Act act) {
        rig.said.clear();
        expect(rig.ports.act(rig.game, act), "the port is asked");
        waitUntil("it answers", [&rig] {
            rig.ports.service();
            return !rig.said.empty();
        });
        return rig.said.front();
    };
    expect(toldAfter(Act::Load) == "There is no quick save yet.", "why not, in its own words");
    expect(toldAfter(Act::Save) == "State saved" &&
               test::need(rig.ports.saves(rig.game), "it still runs").load,
           "a save, which can be loaded then");
}

} // namespace

int main() try {
    const test::ScratchDir options{OPENSU_TEST_SCRATCH, "port_options"};
    aChangeMadeWhileClosedReachesThePort(options.path());
    const test::ScratchDir saves{OPENSU_TEST_SCRATCH, "port_saves"};
    savesAreToldToThePlayer(saves.path());
    return 0;
} catch (...) {
    return test::escaped();
}
