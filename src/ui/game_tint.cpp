#include "game_tint.hpp"

namespace opensu::ui {

theme::Palette GameTint::target() const {
    return follows_ && taken_ ? theme::inGameColours(own_, *taken_) : own_;
}

void GameTint::setTheme(const theme::Palette& own, bool follows) {
    own_ = own;
    follows_ = follows;
    shown_ = target();
    moving_ = false;
}

void GameTint::follow(const std::optional<theme::GameColours>& game, Clock::time_point now) {
    if (game != wanted_) {
        wanted_ = game;
        wantedAt_ = now;
    }
}

bool GameTint::step(Clock::time_point now) {
    if (wanted_ != taken_ && now - wantedAt_ >= rest) {
        taken_ = wanted_;
        if (follows_) {
            from_ = shown_;
            to_ = target();
            began_ = now;
            moving_ = true;
        }
    }
    if (!moving_) {
        return false;
    }
    const float t = std::chrono::duration<float>(now - began_) / std::chrono::duration<float>(fade);
    moving_ = t < 1.0f;
    shown_ = moving_ ? theme::between(from_, to_, t) : to_;
    return true;
}

void GameTint::settle() {
    taken_ = wanted_;
    shown_ = target();
    moving_ = false;
}

} // namespace opensu::ui
