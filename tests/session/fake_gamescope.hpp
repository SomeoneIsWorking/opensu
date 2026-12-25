// A Gamescope for tests of what openSU does with its stage: as Gamescope does, it takes the first
// free name under XDG_RUNTIME_DIR, offers gamescope_windows and gamescope_root_properties there and
// input emulation beside it, and runs its child on them. Its one window is numbered by its name.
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
/// That window's title.
inline std::string fakeTitle(unsigned number) {
    return "Oyun " + std::to_string(number) + " \xc4\x9f";
}

/// Where the fake called `gamescope-<number>` writes, under XDG_RUNTIME_DIR: its process once it
/// is up, a line for each client that asks for its windows, one for each key it is given, and one
/// for each property set on its root, `NAME=value`, a list's values apart by spaces.
std::filesystem::path fakeUp(unsigned number);
std::filesystem::path fakeClients(unsigned number);
std::filesystem::path fakeKeys(unsigned number);
std::filesystem::path fakeProperties(unsigned number);
/// Its Wayland socket, there while it has its name.
std::filesystem::path fakeSocket(unsigned number);

/// Runs the fake with `child` as its program, none when empty, until it is killed or the child
/// ends. On SIGTERM it lets go of its name and sockets at once and goes on ending for a second, as
/// Gamescope does while it frees its GPU.
int runFakeGamescope(std::span<char* const> child);

/// The names the fake gave its child, from the environment.
display::GameDisplay displayFromFake();

} // namespace opensu::test
