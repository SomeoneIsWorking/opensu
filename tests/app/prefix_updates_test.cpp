// Prefix updates through the real shared sessions, against throwaway processes: none where they are
// not allowed or while a game runs, one per prefix and build, and a game started during one joins
// a session of its prefix and holds it after the update left.
#include "prefix_updates.hpp"

#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include "launch/containment.hpp"
#include "launch/shared_sessions.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::app::PrefixUpdates;
using opensu::library::wine::PrefixUpdate;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

bool waitUntil(const std::function<bool()>& predicate) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{20};
    while (std::chrono::steady_clock::now() < until) {
        if (predicate()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{25});
    }
    return predicate();
}

std::string textOf(const fs::path& path) {
    std::ifstream in{path, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
}

/// A prefix whose session's start clears `stopped`, notes the pads it was told of in `starts` and
/// waits for `gate`; its stop leaves `stopped`.
PrefixUpdate prefixIn(const fs::path& dir) {
    PrefixUpdate update;
    update.prefix = dir;
    update.from = "/runners/GE-Proton11-18";
    update.runner.name = "GE-Proton11-19";
    update.runner.proton = "/runners/GE-Proton11-19";
    update.session.key = dir.string();
    update.session.start = {"/bin/sh", "-c",
                            R"(rm -f "$0/stopped"; echo "$TEST_PADS" >> "$0/starts"
until [ -e "$0/gate" ]; do sleep 0.05; done)",
                            dir.string()};
    update.session.stop = {"/bin/sh", "-c", R"(: > "$0/stopped")", dir.string()};
    return update;
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "prefix_updates"};
    const fs::path dir = scratch.path() / "prefix";
    fs::create_directories(dir);
    const PrefixUpdate outdated = prefixIn(dir);
    // As Lutris leaves a prefix, one link's file gone already and one link not Lutris's.
    const PrefixUpdates::FromLutris lutris{.data = scratch.path() / "lutris", .prefixes = {dir}};
    const fs::path extras = lutris.data / "runtime" / "d3d_extras";
    const fs::path system = dir / "drive_c" / "windows" / "system32";
    fs::create_directories(extras);
    fs::create_directories(system);
    std::ofstream{extras / "d3dx9_43.dll"} << "a DLL";
    std::ofstream{scratch.path() / "protons.dll"} << "Proton's";
    fs::create_symlink(extras / "d3dx9_43.dll", system / "d3dx9_43.dll");
    fs::create_symlink(extras / "gone.dll", system / "gone.dll");
    fs::create_symlink(scratch.path() / "protons.dll", system / "protons.dll");
    bool playing = false;
    const PrefixUpdates::Hooks hooks{.outdated =
                                         [&outdated] {
                                             return std::vector<PrefixUpdate>{outdated};
                                         },
                                     .fromLutris = [&lutris]() -> PrefixUpdates::FromLutris {
                                         return {.data = lutris.data, .prefixes = lutris.prefixes};
                                     },
                                     .busy =
                                         [&playing] {
                                             return playing;
                                         },
                                     .padEnvironment =
                                         [] {
                                             return std::vector<std::string>{"TEST_PADS=virtual"};
                                         }};
    opensu::launch::SharedSessions sessions{"opensu-prefix-updates-" + std::to_string(getpid()),
                                            opensu::launch::chooseContainment(),
                                            scratch.path() / "output",
                                            {}};

    PrefixUpdates hidden{sessions, false, hooks};
    hidden.look();
    hidden.service();
    expect(!hidden.running(), "a run that may not update starts nothing");

    PrefixUpdates updates{sessions, true, hooks};
    updates.service();
    expect(!updates.running(), "nothing is looked for before the library or the runners changed");
    playing = true;
    updates.look();
    updates.service();
    expect(!updates.running(), "a running game puts the update off");
    playing = false;
    updates.service();
    expect(updates.running(), "it starts once no game runs");
    expect(waitUntil([&dir] {
               return textOf(dir / "starts") == "virtual\n";
           }),
           "the session starts, told of the pads as a game's is");

    fs::remove_all(lutris.data);
    expect(textOf(system / "d3dx9_43.dll") == "a DLL",
           "with Lutris deleted its game still has the DLL it linked");
    expect(fs::is_symlink(system / "gone.dll") && fs::is_symlink(system / "protons.dll"),
           "other links stay");

    bool joined = false;
    std::jthread game{[&sessions, &outdated, &joined] {
        std::string failure;
        joined = sessions.join(outdated.session, failure);
    }};
    std::ofstream{dir / "gate"} << '\n';
    game.join();
    expect(joined, "a game started during the update gets its prefix's session");
    expect(waitUntil([&updates] {
               return !updates.running();
           }),
           "the update ends");
    expect(!fs::exists(dir / "stopped"), "and leaves the session to the game");
    sessions.leave(outdated.session);
    expect(fs::exists(dir / "stopped"), "the game out, the session is stopped");

    const std::string starts = textOf(dir / "starts");
    updates.look();
    updates.service();
    expect(!updates.running() && textOf(dir / "starts") == starts,
           "a prefix is updated once for a build");

    std::puts("prefix_updates: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
