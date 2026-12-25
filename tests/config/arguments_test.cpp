// The command line as typed values.
#include "config/arguments.hpp"
#include "support/test_main.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

} // namespace

int main() try {
    using opensu::config::Arguments;
    const Arguments none = Arguments::parse({});
    expect(!none.hidden && !none.renderPath && !none.keyboardPrompts && !none.help,
           "no arguments is the plain shell");
    const std::vector<std::string> hidden{"--hidden"};
    expect(Arguments::parse(hidden).hidden, "--hidden asks for the hidden run");
    expect(!Arguments::parse(hidden).startsSteam() && Arguments{}.startsSteam(),
           "a hidden run never starts Steam");
    const std::vector<std::string> sound{"--hidden", "--sound"};
    expect(!Arguments::parse(hidden).playsSounds() && Arguments::parse(sound).playsSounds() &&
               Arguments{}.playsSounds(),
           "a hidden run is silent unless --sound asks for the UI sounds");
    const std::vector<std::string> stage{"--hidden", "--stage"};
    expect(!Arguments::parse(hidden).opensSession() && Arguments::parse(stage).opensSession() &&
               Arguments{}.opensSession(),
           "a hidden run has no stage unless --stage asks for it");
    const std::vector<std::string> session{"--session"};
    expect(Arguments::parse(session).loginSession && !none.loginSession,
           "--session asks for the login session");
    const std::vector<std::string> switchTo{"--switch-to-session"};
    expect(Arguments::parse(switchTo).switchToSession && !Arguments::parse(switchTo).loginSession &&
               !none.switchToSession,
           "--switch-to-session asks for the switch, not the session itself");
    const std::vector<std::string> keeper{"--stage-keeper", "/run/stage", "4242"};
    const Arguments kept = Arguments::parse(keeper);
    expect(kept.stageKeeper && kept.stageKeeper->report == "/run/stage" &&
               kept.stageKeeper->owner == 4242 && !none.stageKeeper,
           "--stage-keeper takes its report and its openSU's pid");
    const std::vector<std::string> ownerless{"--stage-keeper", "/run/stage", "x"};
    expect(!Arguments::parse(ownerless).stageKeeper, "a keeper without a pid is no keeper");
    const std::vector<std::string> render{"--render", "a.png", "--keyboard"};
    const Arguments rendered = Arguments::parse(render);
    expect(rendered.renderPath == "a.png" && rendered.keyboardPrompts && !rendered.hidden,
           "--render takes its file");
    const std::vector<std::string> bare{"--render"};
    expect(!Arguments::parse(bare).renderPath, "--render without a file is ignored");
    const std::vector<std::string> play{"--play", "steam:960090", "--running"};
    const Arguments played = Arguments::parse(play);
    expect(played.play == "steam:960090" && played.onlyRunning && !none.play && !none.onlyRunning,
           "--play takes its game, --running only an openSU that runs");
    const std::vector<std::string> gameless{"--play"};
    expect(!Arguments::parse(gameless).play, "--play without a game is ignored");
    const std::vector<std::string> add{"--add", "/games/a game.exe"};
    expect(Arguments::parse(add).add == "/games/a game.exe" && !none.add, "--add takes its file");
    const std::vector<std::string> check{"--check-theme", "themes/paper"};
    expect(Arguments::parse(check).checkTheme == "themes/paper" && !none.checkTheme,
           "--check-theme takes its folder");
    std::printf("arguments: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
