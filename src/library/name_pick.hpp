// name_pick — the name the player gave a game: the `name` setting at the game's layer. It changes
// only the name the library shows; the source's own name stays what emulators and copies know the
// game by (`Game::sourceTitle`), and no file, store data or install folder changes.
#pragma once

#include <string_view>
#include <vector>

#include "game.hpp"
#include "settings/setting_layers.hpp"

namespace paintedwall::library {

/// The key the name is kept under at the game layer.
inline constexpr std::string_view nameKey = "name";

/// Gives each game the player renamed its name as `title`, keeping its source's in `sourceTitle`.
void applyNamePicks(const settings::SettingLayers& layers, std::vector<Game>& games);

} // namespace paintedwall::library
