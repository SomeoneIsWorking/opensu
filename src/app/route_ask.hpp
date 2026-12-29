// route_ask — a game its store starts in several ways (`Game::routes`) asks the player which one
// before anything else of its start, as Steam does: the answer is made the game's command, and
// "Always use this option" keeps it (`library::startsByKey`), so the next Play does not ask.
#pragma once

#include <functional>
#include <optional>
#include <string>

#include "game_settings.hpp"
#include "launch_mailbox.hpp"
#include "launch_request.hpp"
#include "library/game.hpp"

namespace opensu::app {

class RouteAsk {
  public:
    /// The answer that turns "Always use this option" on or off, and asks again.
    static constexpr const char* always = "always";

    /// Goes on with the start of `game`, whose way is picked.
    using Play = std::function<void(const library::Game& game, LaunchRequest request)>;

    RouteAsk(GameSettings& settings, LaunchMailbox& mailbox, Play play)
        : settings_{settings}, mailbox_{mailbox}, play_{std::move(play)} {
    }

    /// Holds `game`'s start until the player picks; false when nothing is asked, `game` then set
    /// to start the way kept for it.
    [[nodiscard]] bool begin(library::Game& game, const LaunchRequest& request);
    [[nodiscard]] bool waiting() const noexcept {
        return held_.has_value();
    }
    [[nodiscard]] bool holds(const std::string& id) const noexcept {
        return held_ && held_->game.id == id;
    }
    /// The game will not start.
    void cancel();
    /// Takes the answer once there is one. Main loop only.
    void service();

  private:
    struct Held {
        library::Game game;
        LaunchRequest request;
        bool always{false};
    };

    [[nodiscard]] static launch::SteamLaunchQuestion questionOf(const Held& held);

    GameSettings& settings_;
    LaunchMailbox& mailbox_;
    Play play_;
    std::optional<Held> held_;
};

} // namespace opensu::app
