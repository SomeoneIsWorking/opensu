// A tile's runner mark: a store's or an own game's shipped mark, Painted Wall's runner's, or
// another emulator's own icon over its initials.
#include "runner_mark.hpp"

#include <string>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using paintedwall::library::EmulatorOption;
using paintedwall::library::Game;
using paintedwall::library::Source;
using paintedwall::test::expect;
using paintedwall::ui::Icon;
using paintedwall::ui::initials;
using paintedwall::ui::runnerMark;

void testInitials() {
    expect(initials("DuckStation") == "DS", "a name's capitals");
    expect(initials("Ryujinx") == "Ry", "a one-word name's first two letters");
    expect(initials("Dolphin Emu") == "DE", "a name's words' initials");
    expect(initials("eden") == "Ed", "a lower-case name starts upper-case");
    expect(initials("Snes9x (built-in)") == "Sn", "a note in brackets is no part of the name");
    expect(initials("").empty(), "no name, no letters");
}

Game rom(EmulatorOption option) {
    Game game;
    game.source = Source::Rom;
    game.emulator = option.name;
    game.emulatorOptions.push_back(std::move(option));
    return game;
}

void testMarks() {
    Game steam;
    steam.source = Source::Steam;
    const auto store = runnerMark(steam);
    expect(store && store->icon == Icon::Steam, "a store game carries its store's mark");

    EmulatorOption core;
    core.name = "LRPS2";
    core.builtIn = true;
    const auto own = runnerMark(rom(core));
    expect(own && own->icon == Icon::Libretro, "Painted Wall's runner's own mark");

    EmulatorOption duck;
    duck.name = "DuckStation";
    Game played = rom(duck);
    played.runnerIcon = "/kept/duckstation.png";
    const auto mark = runnerMark(played);
    expect(mark && mark->icon == Icon::DuckStation && mark->picture.empty() &&
               mark->letters == "DS",
           "our mark of an emulator, over its own icon");
    EmulatorOption eden;
    eden.name = "Eden";
    Game switchGame = rom(eden);
    switchGame.runnerIcon = "/kept/eden.png";
    const auto edenMark = runnerMark(switchGame);
    expect(edenMark && !edenMark->icon && edenMark->picture == switchGame.runnerIcon,
           "another emulator's own icon where we draw none");
    EmulatorOption other;
    other.name = "Ryujinx";
    const auto plain = runnerMark(rom(other));
    expect(plain && !plain->icon && plain->letters == "Ry",
           "an emulator with no mark of ours shows its initials");

    Game unpicked;
    unpicked.source = Source::Rom;
    expect(!runnerMark(unpicked), "a ROM on no emulator carries no mark");

    Game desk;
    desk.source = Source::Remote;
    desk.hostName = "Desk";
    desk.remote.source = "steam";
    const auto there = runnerMark(desk);
    expect(there && there->icon == Icon::Steam && there->remote,
           "another Painted Wall's game carries its store's mark there, ringed");
    desk.remote = {.platform = "PlayStation",
                   .source = "rom",
                   .option = "DuckStation",
                   .home = {},
                   .runner = {},
                   .runnerId = {},
                   .runnerBuiltIn = false};
    const auto rom = runnerMark(desk);
    expect(rom && rom->icon == Icon::DuckStation && rom->letters == "DS" && rom->remote,
           "its ROM, the mark of its emulator there");
    desk.remote.option.clear();
    desk.remote.runner = "Painted Wall (Beetle PSX)";
    desk.remote.runnerBuiltIn = true;
    const auto builtIn = runnerMark(desk);
    expect(builtIn && builtIn->icon == Icon::Libretro && builtIn->remote,
           "its ROM played one way there, by what plays it: the built-in runner");
    desk.remote.runner = "DuckStation";
    desk.remote.runnerBuiltIn = false;
    const auto oneWay = runnerMark(desk);
    expect(oneWay && oneWay->icon == Icon::DuckStation, "or another emulator's mark");
    desk.runnerIcon = "/kept/eden.png";
    desk.remote.runner = "Eden";
    const auto kept = runnerMark(desk);
    expect(kept && kept->picture == desk.runnerIcon,
           "with the picture this device keeps of that emulator");
    desk.runnerIcon.clear();
    desk.remote = {.platform = "Windows \xC2\xB7 Wine",
                   .source = "own",
                   .option = {},
                   .home = {},
                   .runner = {},
                   .runnerId = {},
                   .runnerBuiltIn = false};
    const auto wine = runnerMark(desk);
    expect(wine && wine->icon == Icon::Wine, "its own game, by what it runs as there");
}

void testWhereElse() {
    Game here;
    here.source = Source::Rom;
    expect(paintedwall::ui::whereElse(here).empty(), "a game only here says nothing");
    here.alsoOn = {"Desk", "Loft"};
    expect(paintedwall::ui::whereElse(here) == "Also on Desk, Loft",
           "one here too says where else");
    Game there;
    there.source = Source::Remote;
    there.hostName = "Desk";
    expect(paintedwall::ui::whereElse(there) == "On Desk", "one only there says where");
}

} // namespace

int main() try {
    testInitials();
    testMarks();
    testWhereElse();
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
