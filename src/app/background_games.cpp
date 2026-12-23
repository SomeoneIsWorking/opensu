#include "background_games.hpp"

#include <algorithm>
#include <exception>
#include <utility>

#include "lucent/log.h"
#include "settings/sound_settings.hpp"

namespace opensu::app {

namespace {

constexpr std::chrono::seconds lookEvery{1};

} // namespace

BackgroundGames::BackgroundGames(const settings::SettingLayers& layers, Hooks hooks)
    : layers_{layers}, hooks_{std::move(hooks)} {
}

void BackgroundGames::follow(const Look& look, Clock::time_point now) {
    if (look.front == front_ && now - looked_ < lookEvery) {
        return;
    }
    looked_ = now;
    front_ = look.front;
    std::erase_if(paused_, [&look](const std::string& id) {
        return std::ranges::find(look.games, id, &Game::id) == look.games.end();
    });
    std::vector<stream::GameVoice> voices;
    for (const Game& game : look.games) {
        const bool behind = game.id != look.front && !look.guests;
        const settings::Behind way =
            behind ? settings::resolveBehind(layers_, game.keys) : settings::Behind::Plays;
        const bool pause = way == settings::Behind::Paused;
        if (pause != paused_.contains(game.id) && hooks_.freeze(game.id, pause)) {
            lucent::info("launch", "{} is {}", game.id,
                         pause ? "paused behind another game" : "playing again");
            if (pause) {
                paused_.insert(game.id);
            } else {
                paused_.erase(game.id);
            }
        }
        // A paused game is silent too: its device would repeat its last sound.
        const float level = way == settings::Behind::Plays
                                ? settings::levelOf(settings::resolveVolume(layers_, game.keys))
                                : 0.0f;
        voices.push_back({.processes = hooks_.processes(game.id), .level = level});
    }
    play(std::move(voices));
}

void BackgroundGames::play(std::vector<stream::GameVoice> voices) {
    if (hooks_.play) {
        hooks_.play(std::move(voices));
        return;
    }
    const bool own = std::ranges::any_of(voices, [](const stream::GameVoice& voice) {
        return voice.level != 1.0f;
    });
    if (!streams_ && (!own || noStreams_)) {
        return;
    }
    try {
        if (!streams_) {
            streams_ = std::make_unique<stream::GameStreams>();
        }
        streams_->play(std::move(voices));
    } catch (const std::exception& failure) {
        noStreams_ = true;
        lucent::info("sound", "games keep their own sound levels: {}", failure.what());
    }
}

} // namespace opensu::app
