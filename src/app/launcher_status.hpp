// launcher_status — what the top bar's badges show: Steam from the client opensu owns, or
// through fumarole from the catalog's last read of it as Epic and GOG are, and Downloads from the
// Downloads page's live rows and the updates waiting.
#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "downloads_board.hpp"
#include "launch/steam_gate.hpp"
#include "launcher_badges.hpp"
#include "library/game.hpp"

namespace opensu::app {

/// One badge per launcher, Steam first, then Downloads and Now playing. `steamClient` is the Steam
/// client's state when Steam comes through it; none when it comes through fumarole. A store not on
/// this machine or not signed in (not added, as Library shows it) is hidden, and Downloads while
/// nothing downloads (an emulator update only on offer does not count) and no update waits; its
/// progress is the bytes moved of all live rows that count them, else the mean of their fractions,
/// else none and it spins, and its count is the live rows plus `updates`, the updates waiting
/// (`UpdatesController::pending`), which alone show it still. Now playing shows while `running`
/// games run here or on paired openSUs.
[[nodiscard]] std::vector<ui::LauncherBadge> launcherBadges(
    std::optional<launch::SteamState> steamClient, std::span<const DownloadRow> downloads,
    std::span<const library::SourceStatus> sources, std::size_t running, std::size_t updates);

/// The badges as `steam=ready epic=failed downloads=ready:40%#3`, hidden ones left out, a ring's
/// progress after `:` and a count after `#`, for the control channel.
[[nodiscard]] std::string describe(std::span<const ui::LauncherBadge> badges);

} // namespace opensu::app
