// update_request — Update and Verify on the details page, in the tile menu and the Updates pane:
// one press starts or queues the job through `Installs` and tells the player, or tells why it
// cannot. A game whose job runs or waits opens the Downloads page instead. An update replaces
// files the store already holds, so it takes no second press.
#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "library/game.hpp"

namespace opensu::app {

class UpdateRequest {
  public:
    struct Hooks {
        /// Starts updating `game`; empty when it started, else why not (`Installs::update`).
        std::function<std::string(const library::Game& game)> start;
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// Starts verifying `game`'s files; empty when it started, else why not
        /// (`Installs::verify`).
        std::function<std::string(const library::Game& game)> verify;
        /// Whether `game` has a job running or waiting (`Installs::underWay`).
        std::function<bool(const library::Game& game)> underWay;
        /// Opens the Downloads page on `game`'s row.
        std::function<void(const library::Game& game)> openDownloads;
    };

    explicit UpdateRequest(Hooks hooks) : hooks_{std::move(hooks)} {
    }

    /// Starts or queues `game`'s update and says so, or says why not; opens Downloads while
    /// `game` has a job under way.
    void request(const library::Game& game);
    /// Queues the update of every game in `games` and says how many.
    void requestAll(const std::vector<library::Game>& games);
    /// Starts or queues the check of `game`'s files and says so, or says why not; opens
    /// Downloads while `game` has a job under way.
    void verify(const library::Game& game);

  private:
    Hooks hooks_;
};

} // namespace opensu::app
