// play_handover — `--play` and `--add` while an openSU runs: its control channel is asked to play
// the game (`/game/play`) or to add the file (`/game/add`), so an entry in Applications or a file
// manager's menu never starts a second shell.
#pragma once

#include <string>

#include "config/config.hpp"

namespace opensu::app {

/// Asks the openSU that runs to play game `id`; whether it took it.
[[nodiscard]] bool playInRunning(const config::Config& config, const std::string& id);
/// Asks the openSU that runs to add the game, ROM or folder at `path`; whether it took it.
[[nodiscard]] bool addInRunning(const config::Config& config, const std::string& path);

} // namespace opensu::app
