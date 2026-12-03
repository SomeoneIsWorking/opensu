#include "focus_follow.hpp"

#include "launch/process_id.hpp"
#include "lucent/log.h"

namespace paintedwall::app {

using display::FocusHolder;

void FocusFollow::attach(std::unique_ptr<display::FocusSource> source, std::uint64_t ownWindow,
                         bool stage) {
    source_ = std::move(source);
    ownWindow_ = ownWindow;
    stage_ = stage;
}

void FocusFollow::service(bool game) {
    if (!source_) {
        return;
    }
    std::optional<display::FocusedWindow> change = source_->takeChange();
    if (change) {
        focused_ = *change;
    } else if (game == game_ || !focused_) {
        return;
    }
    game_ = game;
    const display::FocusParties parties{
        .self = launch::ownProcessId(),
        .ownWindow = ownWindow_,
        .game = game ? hooks_.gamePids() : std::vector<launch::ProcessId>{},
    };
    const FocusHolder was = seen_;
    seen_ = display::holderOf(*focused_, parties);
    holder_ = stage_ && !game ? FocusHolder::PaintedWall : seen_;
    if (seen_ == was) {
        return;
    }
    lucent::info("session", "focus on 0x{:x}: {}", focused_->window,
                 seen_ == FocusHolder::PaintedWall  ? "Painted Wall"
                 : seen_ == FocusHolder::Game       ? "the game"
                 : seen_ == FocusHolder::BigPicture ? "Big Picture"
                                                    : "another window");
    if (seen_ == FocusHolder::BigPicture && closesBigPicture_) {
        requestClose();
        hooks_.takeFocus();
    }
}

void FocusFollow::requestClose() {
    {
        const std::lock_guard lock{closeMutex_};
        closePending_ = true;
    }
    closeWanted_.notify_one();
    if (!closer_.joinable()) {
        closer_ = std::jthread{[this](const std::stop_token& stop) {
            closeOnRequest(stop);
        }};
    }
}

void FocusFollow::closeOnRequest(const std::stop_token& stop) {
    std::unique_lock lock{closeMutex_};
    while (closeWanted_.wait(lock, stop, [this] {
        return closePending_;
    })) {
        closePending_ = false;
        lock.unlock();
        hooks_.closeBigPicture();
        lock.lock();
    }
}

void FocusFollow::bringShellBack() {
    if (!stage_) {
        hooks_.takeFocus();
        return;
    }
    if (seen_ == FocusHolder::BigPicture) {
        requestClose();
    }
}

bool FocusFollow::guideReturns(bool inGame) const noexcept {
    return !inGame && (holder_ == FocusHolder::Other || holder_ == FocusHolder::BigPicture);
}

} // namespace paintedwall::app
