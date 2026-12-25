// gog_achievements — a GOG game's achievements as GOG's servers answer for the player's account.
#pragma once

#include <optional>
#include <stop_token>
#include <string_view>
#include <vector>

#include "achievements/achievement.hpp"
#include "gog_auth.hpp"
#include "net/web_client.hpp"

namespace opensu::library::gog {

/// The list in GOG's answer. Throws std::runtime_error for an answer of another shape.
[[nodiscard]] std::vector<achievements::Achievement> readAchievements(std::string_view answer);

/// Asks GOG for the achievements of game `id`; empty for a game with none. Throws NotSignedIn,
/// std::runtime_error when GOG cannot be read, and RequestStopped once `stop` ends a request.
[[nodiscard]] std::vector<achievements::Achievement> askAchievements(const std::stop_token& stop,
                                                                     const net::WebClient& web,
                                                                     const Auth& auth,
                                                                     std::string_view id);

} // namespace opensu::library::gog
