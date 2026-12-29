// workshop_launch — a Steam game with Workshop items brings them up to date before it starts: the
// launch card stays up while they download, then the game starts, whatever came of them. A game
// with several ways to start asks for one first, and a way without mods waits for no items. A game
// whose items were brought up to date a moment ago starts at once, as each session is a sign-in.
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

#include "launch_mailbox.hpp"
#include "launch_request.hpp"
#include "library/game.hpp"
#include "workshop_service.hpp"

namespace opensu::app {

class WorkshopLaunch {
  public:
    using Clock = WorkshopService::Clock;

    /// How long items brought up to date count as such.
    static constexpr std::chrono::minutes freshFor{20};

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

    /// fumarole's records are in `dataDir`; the player is asked through `mailbox`.
    WorkshopLaunch(WorkshopService& service, LaunchMailbox& mailbox, std::filesystem::path dataDir,
                   Hooks hooks)
        : service_{service}, mailbox_{mailbox}, dataDir_{std::move(dataDir)},
          hooks_{std::move(hooks)} {
    }

    /// Holds `game`'s start while its items are brought up to date; false when it has none to
    /// bring.
    [[nodiscard]] bool begin(const library::Game& game, LaunchRequest request);
    [[nodiscard]] bool waiting() const noexcept {
        return held_.has_value();
    }
    [[nodiscard]] bool holds(const std::string& id) const noexcept {
        return held_ && held_->game.id == id;
    }
    /// The game will not start; its downloads stop.
    void cancel();
    /// Starts the game once its items are done. Main loop only.
    void service();

  private:
    struct Held {
        library::Game game;
        LaunchRequest request;
        std::uint32_t app{0};
        /// Tells an earlier wait's answer from this one's.
        std::uint64_t number{0};
        /// The player is asked which way the game starts.
        bool asking{false};
        bool syncing{false};
        /// Nothing more to wait for.
        bool done{false};
    };

    void looked(const WorkshopService::Answer& answer);
    /// Asks which way the held game starts, or brings its items where it has only one.
    void askOrBring();
    /// Brings the held game's items, joining a download of them under way.
    void bring();
    /// Takes the player's answer once there is one.
    void hearAnswer();

    WorkshopService& service_;
    LaunchMailbox& mailbox_;
    std::filesystem::path dataDir_;
    Hooks hooks_;
    std::optional<Held> held_;
    std::uint64_t begun_{0};
};

} // namespace opensu::app
