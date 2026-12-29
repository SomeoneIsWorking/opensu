// RetroSession against a fake runner: each launch gets its own control file, the port is read once
// the runner announces it, requests come back as done or as the runner's reason, and the load
// failure a runner leaves is handed over once and the file removed.
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#include <unistd.h>

#include "retro_session.hpp"
#include "support/fake_runner.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using test::expect;

std::filesystem::path fileOf(const std::string& entry) {
    return std::filesystem::path{entry.substr(entry.find('=') + 1)};
}

void eachLaunchHasItsOwnFile() {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "retro_session_files"};
    app::RetroSession session{scratch.path() / "opensu"};
    const std::string first = session.begin();
    expect(first == "OPENSU_RETRO_CONTROL=" + (scratch.path() / "opensu").string() + "/retro-" +
                        std::to_string(getpid()) + "-0.json",
           "the environment entry names the runtime directory's control file");
    expect(session.end().empty(), "a launch that left nothing has no failure");
    const std::string second = session.begin();
    expect(second != first, "the next launch gets a new file");
    expect(!session.status(), "no status before a runner announces itself");
    expect(session.saveState() == "the game has no control channel", "nothing to ask yet");
    static_cast<void>(session.end());
}

void requestsReachTheRunner() {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "retro_session_requests"};
    app::RetroSession session{scratch.path()};
    test::FakeRunner runner;
    const std::string entry = session.begin();
    runner.announce(entry);
    const std::optional<app::RetroSession::Status> before = session.status();
    expect(before && before->core == "fake" && before->rom == "/roms/game.gba" &&
               before->frame == 42 && !before->hasState && before->shown,
           "the runner's status is read through the announced port");
    expect(session.loadState() == "no state is saved for this game",
           "a refusal comes back as the runner's reason");
    expect(session.saveState().empty(), "a save is done");
    const std::optional<app::RetroSession::Status> after = session.status();
    expect(after && after->hasState, "the runner has the state");
    expect(session.loadState().empty() && session.reset().empty(), "load and reset are done");
    expect(session.frame() == "png bytes", "the last frame is read");
    const std::vector<app::RetroSession::CoreOption> options = session.options();
    expect(options.size() == 1 && options.front().definition.key == "mgba_color" &&
               options.front().value == "OFF" && options.front().definition.values.size() == 2,
           "the runner's core options are read");
    expect(session.setOption("mgba_color", "GBA").empty(), "an option is set");
    expect(session.options().front().value == "GBA", "the runner holds the new value");
    expect(runner.calls() == std::vector<std::string>{"/state/load", "/state/save", "/state/load",
                                                      "/reset", "/frame.png", "/options", "/option",
                                                      "/options"},
           "each request reached the runner once");
    runner.stop();
    expect(!session.status(), "a runner that is gone has no status");
    expect(session.saveState() == "the game does not answer", "nor does it save");
    expect(session.end().empty(), "a runner's announcement is no failure");
    expect(!std::filesystem::exists(fileOf(entry)), "the control file is removed at the end");
}

/// Quick settings asks for every picture it draws, over a game that needs the time itself.
void definitionsAreAskedForOncePerLaunch() {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "retro_session_definitions"};
    app::RetroSession session{scratch.path()};
    test::FakeRunner runner;
    for (std::size_t launch = 1; launch <= 2; ++launch) {
        const std::string entry = session.begin();
        expect(session.optionDefinitions().empty(), "no definitions before the runner is there");
        runner.announce(entry);
        for (int picture = 0; picture < 50; ++picture) {
            const std::vector<settings::CoreOptionDefinition> read = session.optionDefinitions();
            expect(read.size() == 1 && read.front().key == "mgba_color",
                   "every picture has the core's options");
        }
        expect(runner.calls().size() == launch, "the runner is asked once in a launch");
        static_cast<void>(session.end());
    }
}

void loadFailureIsHandedOver() {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "retro_session_failure"};
    app::RetroSession session{scratch.path()};
    const std::filesystem::path file = fileOf(session.begin());
    std::ofstream{file} << R"({"error": "mGBA cannot load /roms/broken.gba"})";
    expect(!session.status(), "a failure announces no port");
    expect(session.end() == "mGBA cannot load /roms/broken.gba", "the runner's reason is read");
    expect(!std::filesystem::exists(file), "the shell removes the file it read");
    expect(session.end().empty(), "it is handed over once");
}

void rotateIsLeftForTheShell() {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "retro_session_turned"};
    app::RetroSession session{scratch.path()};
    const std::filesystem::path file = fileOf(session.begin());
    std::ofstream{file} << R"({"port": 1, "pid": 1})";
    expect(!session.screenTurned(), "no press, nothing to keep");
    std::ofstream{file} << R"({"turned": true})";
    expect(session.screenTurned() == true, "a press is read while the game runs");
    expect(session.end().empty(), "the choice is no failure");
    expect(session.screenTurned() == true, "and from the file the runner left");
    expect(!session.screenTurned(), "which is handed over once");
}

void aRunningShellsGameIsLeftAlone() {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "retro_session_other_shell"};
    test::FakeRunner theirs;
    const std::filesystem::path file = scratch.path() / "retro-4321-0.json";
    theirs.announce("OPENSU_RETRO_CONTROL=" + file.string());
    app::RetroSession session{scratch.path()};
    session.closeLeftovers([](launch::ProcessId shell) {
        return shell == 4321;
    });
    expect(theirs.calls().empty() && std::filesystem::exists(file),
           "the game of an " OPENSU_DISPLAY_NAME " that still runs plays on");
    session.closeLeftovers([](launch::ProcessId) {
        return false;
    });
    expect(theirs.calls().size() == 2, "and is closed once that one is gone");
    expect(!app::RetroSession::anotherShellRuns(1), "another program's process is no shell");
    expect(app::RetroSession::anotherShellRuns(launch::ownProcessId()),
           "a process of this program is");
}

void leftoversAreClosed() {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "retro_session_leftovers"};
    test::FakeRunner left;
    const std::filesystem::path theirs = scratch.path() / "retro-1-0.json";
    left.announce("OPENSU_RETRO_CONTROL=" + theirs.string());
    std::ofstream{scratch.path() / "retro-1-0.settings.json"} << "{}";
    app::RetroSession session{scratch.path()};
    test::FakeRunner mine;
    const std::string entry = session.begin();
    mine.announce(entry);
    session.closeLeftovers();
    const std::vector<std::string> calls = left.calls();
    expect(calls.size() == 2 && calls[0] == "/suspend" && calls[1] == "/quit",
           "a runner an earlier " OPENSU_DISPLAY_NAME " left is saved and closed");
    expect(!std::filesystem::exists(theirs) &&
               !std::filesystem::exists(scratch.path() / "retro-1-0.settings.json"),
           "its files are removed");
    expect(mine.calls().empty() && std::filesystem::exists(fileOf(entry)),
           "this " OPENSU_DISPLAY_NAME "'s own game is left alone");
    static_cast<void>(session.end());
}

} // namespace

int main() try {
    try {
        eachLaunchHasItsOwnFile();
        requestsReachTheRunner();
        definitionsAreAskedForOncePerLaunch();
        loadFailureIsHandedOver();
        rotateIsLeftForTheShell();
        aRunningShellsGameIsLeftAlone();
        leftoversAreClosed();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: unhandled exception: %s\n", error.what());
        return 1;
    }
    std::printf("retro_session: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
