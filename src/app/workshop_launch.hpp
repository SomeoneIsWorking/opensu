// workshop_launch — a Steam game started while its Workshop items come down waits for them, with
// their progress on the launch card, then starts, whatever came of them. Nothing is checked at a
// start: `workshop_refresh` keeps the items current in the background.
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "launch_request.hpp"
#include "library/game.hpp"
#include "workshop_service.hpp"

namespace opensu::app {

class WorkshopLaunch {
  public:
    struct Hooks {
        /// Starts the game.
        std::function<void(const library::Game& game, LaunchRequest request)> play;
        /// Puts the launch card up.
        std::function<void(const library::Game& game)> show;
        /// The card's line, and how far along when that is known.
        std::function<void(std::string line, std::optional<double> fraction)> update;
        /// Tells the player why the items stay as they are.
        std::function<void(const std::string& text)> say;
    };

    WorkshopLaunch(WorkshopService& service, Hooks hooks)
        : service_{service}, hooks_{std::move(hooks)} {
    }

    /// Holds `game`'s start while its items come down; false when none do.
    [[nodiscard]] bool begin(const library::Game& game, LaunchRequest request);
    [[nodiscard]] bool waiting() const noexcept {
        return held_.has_value();
    }
    [[nodiscard]] bool holds(const std::string& id) const noexcept {
        return held_ && held_->game.id == id;
    }
    /// The game will not start; its items still come, as Downloads shows.
    void cancel() {
        held_.reset();
    }
    /// Starts the game once its items are done. Main loop only.
    void service();

  private:
    struct Held {
        library::Game game;
        LaunchRequest request;
        std::uint32_t app{0};
    };

    WorkshopService& service_;
    Hooks hooks_;
    std::optional<Held> held_;
};

} // namespace opensu::app
