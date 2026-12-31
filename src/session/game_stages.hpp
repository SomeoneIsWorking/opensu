// game_stages — the stages games run on: the shared one, up as long as openSU, for the Steam
// client, games that share a Wine prefix and openSU's browser, and one for each other game, up as
// long as the game. What openSU shows, drives and streams is the stage of the game in front.
#pragma once

#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <stop_token>
#include <string>

#include "display/game_display.hpp"
#include "display/output.hpp"
#include "game_stage.hpp"
#include "launch/game_places.hpp"

namespace opensu::session {

class GameStages final : public launch::GamePlaces {
  public:
    /// Starts the shared stage; `options.name` is empty.
    explicit GameStages(GameStage::Options options);

    /// Waits for the shared stage (`GameStage::waitForDisplay`).
    [[nodiscard]] bool waitForShared(std::chrono::milliseconds wait);
    /// The shared stage. Outlived by this.
    [[nodiscard]] display::GameDisplaySource shared() const;
    /// The stage of the game in front, or the shared one while that game has none of its own.
    /// Outlived by this.
    [[nodiscard]] display::GameDisplaySource front() const;
    /// Puts the game `id` in front, none when empty. Any thread.
    void show(const std::string& id);

    /// The size and rate a game's stage starts at from now on. Any thread.
    void startAt(const display::Output& output);

    [[nodiscard]] std::unique_ptr<launch::GamePlace>
    open(const std::string& id, std::string& failure, const std::stop_token& stop) override;

  private:
    class Place;

    void leave(const std::string& id);

    GameStage::Options options_;
    GameStage shared_;
    mutable std::mutex mutex_;
    /// The games' own stages by game, each the property of its `Place`.
    std::map<std::string, const GameStage*> own_;
    std::string front_;
    /// How many stages were opened, which names them.
    unsigned opened_{0};
};

} // namespace opensu::session
