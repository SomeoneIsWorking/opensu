// epic_achievements — an Epic game's achievements as Epic's store answers for the player's account:
// one GraphQL request for the game's list and the account's record, signed in with legendary's
// session. legendary itself has no command for them in every version players have.
#pragma once

#include <filesystem>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "achievements/achievement.hpp"
#include "net/web_client.hpp"

namespace opensu::library::epic {

struct AchievementHost {
    std::string legendary{"legendary"};
    /// `LEGENDARY_CONFIG_PATH`, whose `metadata/<app>.json` names a game's sandbox.
    std::filesystem::path legendaryConfig;
    /// openSU's name and version for the request.
    std::string client{};
    std::string store{"https://launcher.store.epicgames.com/graphql"};
};

/// The list in Epic's answer; empty for a game with none. Throws std::runtime_error for an answer
/// of another shape.
[[nodiscard]] std::vector<achievements::Achievement> readAchievements(std::string_view answer);

/// Asks Epic for `app`'s achievements. Throws std::runtime_error when legendary has no session or
/// Epic cannot be read, and RequestStopped once `stop` ends the request.
[[nodiscard]] std::vector<achievements::Achievement> askAchievements(const std::stop_token& stop,
                                                                     const net::WebClient& web,
                                                                     const AchievementHost& host,
                                                                     const std::string& app);

} // namespace opensu::library::epic
