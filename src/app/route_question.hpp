// route_question — the ways a store's game starts (`Game::routes`) put to the player, their answer
// made the game's command, and which of the ways play its mods.
#pragma once

#include <string>

#include "launch/steam_gate.hpp"
#include "library/game.hpp"

namespace opensu::app {

/// Asks which of `game`'s ways to start it by.
[[nodiscard]] launch::SteamLaunchQuestion routeQuestion(const library::Game& game);

/// Whether the way `answer` picks plays `game`'s mods, as its store names the ways: every way does
/// where none is named for mods.
[[nodiscard]] bool playsMods(const library::Game& game, const std::string& answer);

/// Makes `game` start the way `answer` picks, with nothing left to ask.
void startAsAnswered(const std::string& answer, library::Game& game);

} // namespace opensu::app
