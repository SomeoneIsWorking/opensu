#include "background_games.hpp"

#include <algorithm>
#include <exception>
#include <utility>

#include "lucent/log.h"
#include "settings/sound_settings.hpp"

namespace opensu::app {

namespace {

constexpr std::chrono::milliseconds lookEvery{250};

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
    std::vector<Level> levels;
    for (const Game& game : look.games) {
        if (game.suspended) {
            paused_.erase(game.id);
            levels.push_back({.id = game.id, .level = 0.0f});
            continue;
        }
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
        levels.push_back({.id = game.id, .level = level});
    }
    play(levels);
}

void BackgroundGames::play(const std::vector<Level>& levels) {
    if (hooks_.play) {
        hooks_.play(levels);
        return;
    }
    const bool own = std::ranges::any_of(levels, [](const Level& each) {
        return each.level != 1.0f;
    });
    if (!streams_ && (!own || noStreams_)) {
        return;
    }
    try {
        if (!streams_) {
            streams_ = std::make_unique<stream::GameStreams>();
        }
        std::erase_if(heard_, [&levels](const auto& game) {
            return std::ranges::find(levels, game.first, &Level::id) == levels.end();
        });
        const std::vector<launch::ProcessId> playing = streams_->playing();
        std::vector<stream::GameVoice> voices;
        for (const Level& game : levels) {
            std::set<launch::ProcessId>& heard = heard_[game.id];
            for (const launch::ProcessId pid : playing) {
                if (!heard.contains(pid) && hooks_.owns(game.id, pid)) {
                    heard.insert(pid);
                }
            }
            voices.push_back({.processes = {heard.begin(), heard.end()}, .level = game.level});
        }
        streams_->play(std::move(voices));
    } catch (const std::exception& failure) {
        noStreams_ = true;
        lucent::info("sound", "games keep their own sound levels: {}", failure.what());
    }
}

} // namespace opensu::app
