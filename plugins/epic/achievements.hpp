// achievements — an Epic game's achievements as Epic's store answers for the player's account: one
// GraphQL request for the game's list and the account's record.
#pragma once

#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "achievements/achievement.hpp"
#include "hosts.hpp"
#include "session.hpp"
#include "web_client.hpp"

namespace opensu::epic {

/// The list in Epic's answer; empty for a game with none. Throws std::runtime_error for an answer
/// of another shape.
[[nodiscard]] std::vector<achievements::Achievement> readAchievements(std::string_view answer);

/// Asks Epic for those of the game the catalogue files under `space`. Throws SignedOut, Stopped or
/// std::runtime_error.
[[nodiscard]] std::vector<achievements::Achievement>
askAchievements(const std::stop_token& stop, const Hosts& hosts, const net::WebClient& web,
                const Session& session, const std::string& space);

} // namespace opensu::epic
