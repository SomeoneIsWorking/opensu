#include "unlock_notice.hpp"

#include <utility>

namespace opensu::ui {

void UnlockNotice::add(Unlock unlock) {
    waiting_.push_back(std::move(unlock));
}

void UnlockNotice::tick(Clock::time_point now) {
    if (holding_ && now - shownAt_ >= unlockNoticeHold) {
        fade_.hide(now);
        holding_ = false;
    }
    if (holding_ || waiting_.empty() || fade_.visible(now)) {
        return;
    }
    shown_ = std::move(waiting_.front());
    waiting_.pop_front();
    shownAt_ = now;
    holding_ = true;
    fade_.show(now);
}

void UnlockNotice::clear() {
    waiting_.clear();
    fade_ = PanelFade{unlockNoticeFade};
    holding_ = false;
}

} // namespace opensu::ui
