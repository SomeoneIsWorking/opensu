// background_games — what the games behind the one in front do, and how loud each game plays:
// Sound › When another game is in front and Sound › Volume, kept true on the running games a few
// times a second and as the one in front changes. Main loop only.
#pragma once

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "launch/process_id.hpp"
#include "settings/setting_layers.hpp"
#include "stream/game_streams.hpp"

namespace opensu::app {

class BackgroundGames {
  public:
    using Clock = std::chrono::steady_clock;

    struct Game {
        std::string id;
        settings::LayerKeys keys;
        /// Suspended by `GameLaunch`, which holds it still; it is only kept silent here.
        bool suspended{false};
    };
    /// What runs now.
    struct Look {
        std::vector<Game> games;
        /// The game the player is in; empty when that is none of `games`.
        std::string front;
        /// Someone on another device plays here, so every game keeps playing.
        bool guests{false};
    };
    struct Level {
        std::string id;
        float level{1.0f};
    };
    struct Hooks {
        /// Whether the process is one of the running game's.
        std::function<bool(const std::string& id, launch::ProcessId pid)> owns;
        /// Holds a game still or lets it go; whether it took.
        std::function<bool(const std::string& id, bool frozen)> freeze;
        /// Sets the games' sound levels; openSU's own streams when empty.
        std::function<void(const std::vector<Level>& levels)> play{};
    };

    BackgroundGames(const settings::SettingLayers& layers, Hooks hooks);

    void follow(const Look& look, Clock::time_point now);
    /// Whether the running game `id` is held still.
    [[nodiscard]] bool paused(const std::string& id) const {
        return paused_.contains(id);
    }

  private:
    void play(const std::vector<Level>& levels);

    const settings::SettingLayers& layers_;
    Hooks hooks_;
    Clock::time_point looked_{};
    std::string front_;
    std::set<std::string> paused_;
    /// Made for the first game that plays at a level of its own.
    std::unique_ptr<stream::GameStreams> streams_;
    bool noStreams_{false};
    /// The processes of each game that have played sound.
    std::map<std::string, std::set<launch::ProcessId>> heard_;
};

} // namespace opensu::app
