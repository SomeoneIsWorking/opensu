#include "game_tint.hpp"

namespace opensu::ui {

theme::Palette GameTint::target() const {
    if (!taken_ || use_ == theme::GameColourUse::None) {
        return own_;
    }
    return use_ == theme::GameColourUse::Full ? theme::inGameHue(own_, *taken_)
                                              : theme::inGameColours(own_, *taken_);
}

void GameTint::setTheme(const theme::Palette& own, theme::GameColourUse use) {
    own_ = own;
    use_ = use;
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
        if (use_ != theme::GameColourUse::None) {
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
