// lutris_games — the games Lutris has installed that openSU can start, read only from its `pga.db`
// (SQLite, opened immutable so nothing is written beside it) and its YAML, as the player's own
// games to keep: a Windows `.exe` of its Wine runner or a Linux program, each whole with its
// arguments, folder, prefix, environment, DLL overrides and the Steam app Lutris knows it as (its
// Steam service id, or the umu `GAMEID` in its config). Which Wine Lutris runs it under is not
// read: openSU's own choice does.
#pragma once

#include <optional>
#include <vector>

#include "lutris_config.hpp"
#include "own_games.hpp"

namespace opensu::library::own {

/// Those games (`lutris::foldersOf`), by name, their files there or not; nothing when Lutris has no
/// database. Throws when the database is there but cannot be read.
[[nodiscard]] std::optional<std::vector<Entry>> lutrisGames(const lutris::Folders& lutris);

} // namespace opensu::library::own
