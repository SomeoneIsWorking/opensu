// gog_achievements — a GOG game's achievements as GOG's servers answer for the player's account.
// Each game is a client of its own there: its id and secret are in the manifest of its Windows
// build, and the player's sign-in buys a token for it.
#pragma once

#include <optional>
#include <stop_token>
#include <string_view>
#include <vector>

#include "achievements/achievement.hpp"
#include "gog_auth.hpp"
#include "net/web_client.hpp"

namespace opensu::library::gog {

/// The client a build manifest, compressed as GOG serves it or not, names; nothing for a game
/// without one.
[[nodiscard]] std::optional<GameClient> clientIn(std::string_view manifest);

/// The list in GOG's answer. Throws std::runtime_error for an answer of another shape.
[[nodiscard]] std::vector<achievements::Achievement> readAchievements(std::string_view answer);

/// Asks GOG for the achievements of game `id`; empty for a game with none. Throws NotSignedIn,
/// std::runtime_error when GOG cannot be read, and RequestStopped once `stop` ends a request.
[[nodiscard]] std::vector<achievements::Achievement> askAchievements(const std::stop_token& stop,
                                                                     const net::WebClient& web,
                                                                     const Auth& auth,
                                                                     std::string_view id);

} // namespace opensu::library::gog
