// The options a player gives a game: read as Steam's launch options are and added to whatever
// starts that copy.
#include "library/launch_options.hpp"

#include <cstdio>
#include <string>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu::library;
using opensu::test::expect;
using Words = std::vector<std::string>;

void optionsAreReadAsSteamsAre() {
    std::string refusal;
    expect(readLaunchOptions("-windowed --name 'A B'", refusal) ==
               LaunchOptions{.environment = {}, .arguments = {"-windowed", "--name", "A B"}},
           "plain words are the game's arguments, quotes kept together");
    expect(readLaunchOptions("DXVK_HUD=fps LANG=C %command% -dx11", refusal) ==
               LaunchOptions{.environment = {"DXVK_HUD=fps", "LANG=C"}, .arguments = {"-dx11"}},
           "NAME=value before %command% is set for the game");
    expect(readLaunchOptions("  ", refusal) == LaunchOptions{} && refusal.empty(),
           "nothing typed is no options");
    expect(!readLaunchOptions("-name 'A", refusal) && refusal == "a quote is left open",
           "an open quote is refused");
    expect(!readLaunchOptions("gamemoderun %command%", refusal) &&
               refusal == "only NAME=value can stand before %command%, not gamemoderun",
           "a program around the game is refused by name");
}

void theyReachEveryStart() {
    const LaunchOptions options{.environment = {"A=1"}, .arguments = {"-w"}};
    Game steam;
    steam.launch.args = {"-applaunch", "70"};
    addLaunchOptions(options, steam);
    expect(steam.launch.args == Words{"-applaunch", "70", "-w"} &&
               steam.launch.environment == Words{"A=1"},
           "a command takes them at its end");
    Game fumarole;
    fumarole.fromFumarole = true;
    fumarole.launch.args = {"launch", "70", "--wine", "wine"};
    addLaunchOptions(options, fumarole);
    expect(fumarole.launch.args == Words{"launch", "70", "--wine", "wine", "--", "-w"},
           "fumarole takes them after --");
}

void aCopyKeepsItsOwn() {
    Game game;
    game.id = "epic:hades";
    game.source = Source::Epic;
    game.installed = true;
    opensu::settings::SettingLayers layers;
    expect(takesLaunchOptions(game) && launchOptionsOf(layers, game).empty(), "none at first");
    layers.set({opensu::settings::Layer::Kind::Game, "epic:hades"}, launchOptionsKey, "-w");
    expect(launchOptionsOf(layers, game) == "-w", "kept for the copy");
    game.source = Source::Rom;
    expect(!takesLaunchOptions(game), "a ROM's emulator has settings of its own");
}

} // namespace

int main() try {
    optionsAreReadAsSteamsAre();
    theyReachEveryStart();
    aCopyKeepsItsOwn();
    std::printf("launch_options: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
