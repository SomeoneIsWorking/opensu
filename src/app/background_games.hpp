// background_games — what the games behind the one in front do, and how loud each game plays:
// Sound › When another game is in front and Sound › Volume, kept true on the running games about
// once a second and as the one in front changes. Main loop only.
#pragma once

#include <chrono>
#include <functional>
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
    };
    /// What runs now.
    struct Look {
        std::vector<Game> games;
        /// The game the player is in; empty when that is none of `games`.
        std::string front;
        /// Someone on another device plays here, so every game keeps playing.
        bool guests{false};
    };
    struct Hooks {
        std::function<std::vector<launch::ProcessId>(const std::string& id)> processes;
        /// Holds a game still or lets it go; whether it took.
        std::function<bool(const std::string& id, bool frozen)> freeze;
        /// Sets the games' sound levels; openSU's own streams when empty.
        std::function<void(std::vector<stream::GameVoice> voices)> play{};
    };

    BackgroundGames(const settings::SettingLayers& layers, Hooks hooks);

    void follow(const Look& look, Clock::time_point now);
    /// Whether the running game `id` is held still.
    [[nodiscard]] bool paused(const std::string& id) const {
        return paused_.contains(id);
    }

  private:
    void play(std::vector<stream::GameVoice> voices);

    const settings::SettingLayers& layers_;
    Hooks hooks_;
    Clock::time_point looked_{};
    std::string front_;
    std::set<std::string> paused_;
    /// Made for the first game that plays at a level of its own.
    std::unique_ptr<stream::GameStreams> streams_;
    bool noStreams_{false};
};

} // namespace opensu::app
