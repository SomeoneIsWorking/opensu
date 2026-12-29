// version_names — what each version of a game is called beside the others: its console or store,
// and what tells two of one console apart. Pure.
#pragma once

#include <string>
#include <vector>

#include "library/game.hpp"

namespace opensu::ui {

/// Where a version comes from as its page names it: "PlayStation 2 · LRPS2", "Windows · Wine",
/// "Dusklight" (a port's own name), "Country-Box" (the program that runs an added game,
/// `own::programOf`), "Linux · AppImage", "Linux", "Steam", "On Desk".
[[nodiscard]] std::string versionLabel(const library::Game& game);

/// The `versionLabel` of each of one game's `versions`. Those that share one say how they differ
/// too: the builds of one game by their system ("macOS", "Windows"), others by their dump's tags
/// ("PlayStation · USA"), else by what differs in added games' titles, else their file's name, else
/// its folder's.
[[nodiscard]] std::vector<std::string> versionNames(const std::vector<library::Game>& versions);

/// `verb` for the version `versionNames` calls `name`: "Play (Steam)", and "Play macOS" where the
/// name is only the build's system.
[[nodiscard]] std::string versionVerb(const std::string& verb, const library::Game& game,
                                      const std::string& name);

/// A port on offer: it stands in the list of ports, not among the game's versions.
[[nodiscard]] bool offeredPort(const library::Game& game);

} // namespace opensu::ui
