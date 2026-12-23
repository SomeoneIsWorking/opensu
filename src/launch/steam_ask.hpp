// steam_ask — what Steam's launch asks and waits on, brought to the player and answered: a client
// openSU owns shows its own dialogs where no one sees them.
#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>

#include "library/game.hpp"
#include "steam_gate.hpp"

namespace opensu::launch {

class SteamAsk {
  public:
    /// The player's answer to a question, asked for again and again until there is one.
    using Player = std::function<std::optional<SteamLaunchReply>(const SteamLaunchQuestion&)>;

    enum class Outcome : std::uint8_t {
        /// Nothing was asked, the player has not answered yet, or the launch goes on.
        GoesOn,
        /// The player cancelled the launch.
        Cancelled,
        /// Steam did not take the answer.
        Refused,
    };

    /// All three outlive this.
    SteamAsk(SteamGate& steam, const library::Game& game, const Player& player);

    /// Handles what `launch`, this launch's action, asks now.
    [[nodiscard]] Outcome service(const SteamAppActivity& launch);

  private:
    /// Steam answers some of its requests itself, from a choice it keeps, within this.
    static constexpr std::chrono::seconds settleTime{2};

    SteamGate& steam_;
    const library::Game& game_;
    const Player& player_;
    /// The action and request that stand, and since when; Steam's record lags an answer.
    std::pair<int, std::string> standing_{};
    std::chrono::steady_clock::time_point since_{};
    bool answered_{false};
};

} // namespace opensu::launch
