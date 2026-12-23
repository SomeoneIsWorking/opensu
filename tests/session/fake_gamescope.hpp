// A Gamescope for tests of what openSU does with its stage: as Gamescope does, it takes the first
// free name under XDG_RUNTIME_DIR, offers gamescope_windows there and input emulation beside it,
// and runs its child on them. Its one window is numbered by its name.
#pragma once

#include <filesystem>
#include <span>
#include <string>

#include "display/game_display.hpp"

namespace opensu::test {

/// The window the fake called `gamescope-<number>` shows.
inline constexpr unsigned fakeWindow(unsigned number) {
    return 100 + number;
}

/// Where the fake called `gamescope-<number>` writes, under XDG_RUNTIME_DIR: its process once it
/// is up, a line for each client that asks for its windows, and one for each key it is given.
std::filesystem::path fakeUp(unsigned number);
std::filesystem::path fakeClients(unsigned number);
std::filesystem::path fakeKeys(unsigned number);

/// Runs the fake with `child` as its program, none when empty, until it is killed or the child
/// ends.
int runFakeGamescope(std::span<char* const> child);

/// The names the fake gave its child, from the environment.
display::GameDisplay displayFromFake();

} // namespace opensu::test
