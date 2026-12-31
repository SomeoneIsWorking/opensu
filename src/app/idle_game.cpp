#include "idle_game.hpp"

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "lucent/log.h"
#include "stream/player_watch.hpp"

namespace opensu::app {

void IdleGame::follow(const Pass& pass, Clock::time_point now) {
    if (pass.gameId != gameId_ || pass.touched || std::exchange(answered_, false)) {
        gameId_ = pass.gameId;
        played_ = now;
        close();
    }
    played_ = std::max(played_, pass.guest.value_or(played_));
    const stream::Idleness idleness =
        gameId_.empty() ? stream::Idleness::Played : stream::idlenessOf(now - played_, pass.limit);
    if (idleness == stream::Idleness::Played) {
        close();
        return;
    }
    if (idleness == stream::Idleness::Warned) {
        if (title_.empty()) {
            ask(pass);
        }
        return;
    }
    close();
    // Asked again after as long when it could not be suspended.
    played_ = now;
    const bool suspended = suspend_(gameId_);
    lucent::info("idle", "nobody plays {}: {}", pass.title,
                 suspended ? "suspended" : "it cannot be suspended");
}

void IdleGame::ask(const Pass& pass) {
    title_ = "Still playing?";
    sounds_.play(audio::Effect::Open);
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    choices.push_back({.label = "Keep playing",
                       .chosen =
                           [this] {
                               answered_ = true;
                           },
                       .kind = gpu2d::ui::ButtonKind::Primary,
                       .exits = true});
    navigator_.push(std::make_unique<gpu2d::ui::Dialog>(
        title_,
        "Nobody has touched " + pass.title +
            " for a while. In a minute it is suspended, and Resume goes on from here. Any button "
            "keeps it going.",
        std::move(choices), 0));
}

void IdleGame::close() {
    if (title_.empty()) {
        return;
    }
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (screen->id() == "dialog" && screen->title() == title_) {
            navigator_.closeFrom(*screen);
            break;
        }
    }
    title_.clear();
}

} // namespace opensu::app
