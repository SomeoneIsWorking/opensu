// web_lookup — a browser shortcut's address for the game in front: `{game}` is its title and
// `{store}` its page on its store.
#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "library/game.hpp"

namespace opensu::library {

/// The game's page on its store: a Steam app's own (also of a game matched to one), GOG's and
/// Epic's search for its title. Empty for a game of no store.
[[nodiscard]] std::string storePageOf(const Game& game);

/// `address` with its placeholders filled for `game`; nothing when it names one `game` cannot
/// fill, or there is no game.
[[nodiscard]] std::optional<std::string> filledAddress(std::string_view address, const Game* game);

/// What the player typed as an address the browser opens, `https://` put before a bare host;
/// nothing for text that is no web address.
[[nodiscard]] std::optional<std::string> webAddressOf(std::string_view typed);

} // namespace opensu::library
