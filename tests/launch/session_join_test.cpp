// A game started beside its session: its program hears when it may use the session, the session
// ends with its last game, and one that fails or is given up tells the program so.
#include "launch/session_join.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "launch/containment.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
namespace launch = opensu::launch;
using opensu::library::SharedSession;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

std::string lineOf(const fs::path& file) {
    std::ifstream in{file};
    std::string line;
    std::getline(in, line);
    return line;
}

void settle(const launch::SessionJoin& join) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{20};
    while (join.pending() && std::chrono::steady_clock::now() < until) {
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    expect(!join.pending(), "the session's start ends");
}

SharedSession place(const fs::path& dir, const std::string& start) {
    return {.key = dir.string(),
            .start = {"/bin/sh", "-c", start, (dir / "go").string()},
            .stop = {"/bin/sh", "-c", ": > \"$0\"", (dir / "stopped").string()},
            .environment = {},
            .gate = "GATE"};
}

void run(const fs::path& dir) {
    launch::SharedSessions sessions{"opensu-join", launch::chooseContainment(), dir / "logs", {}};
    const fs::path gate = dir / "gate";
    const fs::path stopped = dir / "stopped";

    const SharedSession slow = place(dir, "while [ ! -e \"$0\" ]; do sleep 0.05; done");
    launch::SessionJoin first;
    launch::SessionJoin second;
    expect(first.open(gate) && second.open(dir / "gate2"), "the files are made");
    first.begin(sessions, slow);
    second.begin(sessions, slow);
    std::this_thread::sleep_for(std::chrono::milliseconds{200});
    expect(first.pending() && lineOf(gate).empty(), "the game hears nothing before it is up");
    std::ofstream{dir / "go"} << "";
    settle(first);
    settle(second);
    expect(lineOf(gate) == "up" && lineOf(dir / "gate2") == "up", "both games hear it is up");
    expect(first.failure().empty(), "and it did not fail");
    first.end();
    expect(!fs::exists(stopped) && !fs::exists(gate), "the other game keeps it");
    second.end();
    expect(fs::exists(stopped), "the last one ends it");

    launch::SessionJoin failed;
    expect(failed.open(gate), "the file is made");
    const SharedSession broken = place(dir, "exit 3");
    failed.begin(sessions, broken);
    settle(failed);
    expect(lineOf(gate) == "failed" && !failed.failure().empty(), "a failed start is told");
    failed.end();

    fs::remove(dir / "go");
    launch::SessionJoin cancelled;
    expect(cancelled.open(gate), "the file is made");
    cancelled.begin(sessions, slow);
    const auto began = std::chrono::steady_clock::now();
    cancelled.end();
    expect(std::chrono::steady_clock::now() - began < std::chrono::seconds{15},
           "a game closed meanwhile does not wait for the start");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "session-join"};
    run(scratch.path());
    std::puts("session_join: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
