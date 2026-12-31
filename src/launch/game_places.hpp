// game_places — where each game shows: a display of its own, or the one games share.
#pragma once

#include <memory>
#include <stop_token>
#include <string>

#include "display/game_display.hpp"
#include "game_windows.hpp"

namespace opensu::launch {

/// One game's own display, there until this goes.
class GamePlace {
  public:
    GamePlace() = default;
    GamePlace(const GamePlace&) = delete;
    GamePlace& operator=(const GamePlace&) = delete;
    GamePlace(GamePlace&&) = delete;
    GamePlace& operator=(GamePlace&&) = delete;
    virtual ~GamePlace() = default;

    [[nodiscard]] virtual display::GameDisplaySource display() const = 0;
    /// The windows shown there, for the thread running the game's launch.
    [[nodiscard]] virtual GameWindows& windows() = 0;
};

class GamePlaces {
  public:
    GamePlaces() = default;
    GamePlaces(const GamePlaces&) = delete;
    GamePlaces& operator=(const GamePlaces&) = delete;
    GamePlaces(GamePlaces&&) = delete;
    GamePlaces& operator=(GamePlaces&&) = delete;
    virtual ~GamePlaces() = default;

    /// A display for the game `id` alone, up; null with `failure`, or with none once `stop` asked
    /// to end the wait. Outlived by this. Any thread.
    [[nodiscard]] virtual std::unique_ptr<GamePlace>
    open(const std::string& id, std::string& failure, const std::stop_token& stop) = 0;
};

} // namespace opensu::launch
