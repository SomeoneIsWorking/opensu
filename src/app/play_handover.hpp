// play_handover — `--play` while an openSU runs: its control channel is asked to play the game
// (`/game/play`), so an entry in Applications never starts a second shell.
#pragma once

#include <string>

#include "config/config.hpp"

namespace opensu::app {

/// Asks the openSU that runs to play game `id`; whether it took it.
[[nodiscard]] bool playInRunning(const config::Config& config, const std::string& id);

} // namespace opensu::app
