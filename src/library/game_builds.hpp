// game_builds — a game whose store keeps this OS's own build and the Windows one side by side:
// which of them Play starts, each as an entry of its own for a page with a row per build, and the
// names their rows and jobs go by. What the player keeps of the game (play time, settings, saves)
// stays under `Game::id`, whichever build it is. Pure.
#pragma once

#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "game.hpp"

namespace opensu::library {

/// Takes the installed build `game` starts out of it.
[[nodiscard]] BuildInstall takeInstall(Game& game);
/// Has `game` start `install`; its other build stays as it is.
void startFrom(Game& game, BuildInstall install);
/// Has `game`, with both builds installed, start the other one.
void swapBuilds(Game& game);

/// Marks the games in `windows` as Windows first and has Play start that build where both are here,
/// this OS's own for every other game. `throughFumarole` are the games the player runs through
/// fumarole's copy (`Settings::throughFumarole`): where that copy is the Windows build beside
/// Steam's own one, that is the same wish.
void applyBuildPicks(std::vector<Game>& games, const std::set<std::string>& windows,
                     const std::set<std::string>& throughFumarole);

/// Whether `game` has two builds to tell apart here: both installed, or both on offer.
[[nodiscard]] bool hasTwoBuilds(const Game& game);
/// The build `game` stands for: the installed one Play starts, else the one Install takes.
[[nodiscard]] StoreBuild buildOf(const Game& game);
/// The system `game`'s build is for: "macOS", "Linux", "Windows".
[[nodiscard]] std::string systemOf(const Game& game);
/// `game` as an entry per build, the one Play starts first; `game` alone with one build.
[[nodiscard]] std::vector<Game> buildsOf(const Game& game);

/// The store games with an update to install, each build of a game with two on its own.
[[nodiscard]] std::vector<Game> updatable(const std::vector<Game>& games);

/// What a row or a job of `game` goes by: its id, which its Windows build follows with "@windows"
/// where it has two.
[[nodiscard]] std::string buildKey(const Game& game);
/// The same of the store's id.
[[nodiscard]] std::string buildSourceId(const Game& game);
/// The game's or the store's id in a `buildKey` or `buildSourceId`.
[[nodiscard]] std::string gameOfKey(std::string_view key);
/// The build of `game` that `key` names; `game` itself when it has none of that name.
[[nodiscard]] Game buildNamed(const Game& game, std::string_view key);
/// The title with its build where the game has two: "Slay the Spire (Windows)".
[[nodiscard]] std::string buildTitle(const Game& game);

} // namespace opensu::library
