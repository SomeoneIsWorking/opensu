// retro_achievements — a ROM's achievements as RetroAchievements answers for the player's account,
// without the game running: its file's hash names the game there, and either sign-in reads the
// list, the token a password bought or the account's web API key.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "achievements/achievement.hpp"
#include "net/web_client.hpp"

namespace opensu::library::retro_achievements {

struct Login {
    enum class Kind : std::uint8_t {
        /// What the password bought: games sign in with it and unlock.
        Token,
        /// The key on the account's settings page, which reads and unlocks nothing.
        WebKey,
    };

    std::string user;
    /// The token or the key.
    std::string secret;
    Kind kind{Kind::Token};
};

struct Service {
    /// openSU's name and version for the requests.
    std::string client;
    /// Replaces RetroAchievements' own server; empty for its own.
    std::string server{};
};

/// The list in the web API's answer for a game and a player, in the game's order. Throws
/// std::runtime_error for an answer of another shape.
[[nodiscard]] std::vector<achievements::Achievement> readProgress(std::string_view answer,
                                                                  const Service& service);

/// The name of the account called `user`, as it writes it, asked with `key`. Throws
/// std::runtime_error, in words for the player, when either is refused, and RequestStopped once
/// `stop` ends the request.
[[nodiscard]] std::string askName(const std::stop_token& stop, const net::WebClient& web,
                                  const Service& service, const std::string& user,
                                  const std::string& key);

/// The achievements of `rom` of the ES-DE system `system`; empty when RetroAchievements does not
/// know the file. A token's answer does not tell when one was unlocked. Throws std::runtime_error
/// when it cannot be read, and RequestStopped once `stop` ends a request.
[[nodiscard]] std::vector<achievements::Achievement>
askAchievements(const std::stop_token& stop, const net::WebClient& web, const Service& service,
                const Login& login, std::string_view system, const std::filesystem::path& rom);

} // namespace opensu::library::retro_achievements
