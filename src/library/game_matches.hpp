// game_matches — the Steam apps a game could be, for Match a different game: Steam's store search
// by name (`identify::storeSearchUrl`, `parseStoreSearch`), each app's release year from the
// store's `appdetails`, and the name of the app a game is matched to now.
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "game_identify.hpp"

namespace opensu::library::matches {

/// `name`, then it without its last word, and so on to its first: what a search tries in turn.
[[nodiscard]] std::vector<std::string> shorterNames(std::string_view name);

/// The store's `appdetails` for `appId`, only its release date.
[[nodiscard]] std::string releaseDateUrl(std::string_view appId,
                                         std::string_view store = identify::steamStore);

/// The year `appId` came out on Steam in an `appdetails` answer; empty when it says none.
[[nodiscard]] std::string parseReleaseYear(std::string_view json, std::string_view appId);

/// The store's `appdetails` for `appId`, its basic facts, the name among them.
[[nodiscard]] std::string basicDetailsUrl(std::string_view appId,
                                          std::string_view store = identify::steamStore);

/// The name of `appId` in an `appdetails` answer; empty when it gives none.
[[nodiscard]] std::string parseAppName(std::string_view json, std::string_view appId);

} // namespace opensu::library::matches
