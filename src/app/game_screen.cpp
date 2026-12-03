#include "game_screen.hpp"

#include <stdexcept>

namespace paintedwall::app {

void GameScreen::attachOverlay(EmbedSocket& embed, bool hostsGames) {
    if (window_ == nullptr) {
        throw std::logic_error{"the overlay was attached before the window"};
    }
    overlay_ = openGameOverlay(*window_, embed, hostsGames);
}

void GameScreen::showWindow(bool shown) {
    if (!hidden_ && window_ != nullptr) {
        window_->setShown(shown);
    }
}

void GameScreen::takeFocus() {
    if (overlay_ && !running_) {
        showWindow(false);
        showWindow(true);
    }
}

void GameScreen::setRunning(bool running) {
    running_ = running;
    closing_ = false;
    mode_ = display::OverlayMode::Hidden;
    if (overlay_) {
        if (running) {
            overlay_->enter();
        } else {
            overlay_->leave();
        }
    } else {
        showWindow(!running);
    }
}

void GameScreen::show(display::OverlayMode wanted) {
    if (wanted == mode_) {
        return;
    }
    const bool wasInteractive = display::takesPads(mode_);
    const bool interactive = display::takesPads(wanted);
    mode_ = wanted;
    if (overlay_) {
        if (!closing_) {
            overlay_->show(wanted);
        }
    } else if (interactive != wasInteractive) {
        showWindow(interactive);
    }
    if (interactive != wasInteractive) {
        blockPads_(interactive);
    }
}

} // namespace paintedwall::app
