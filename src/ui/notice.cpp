#include "notice.hpp"

#include <algorithm>
#include <utility>

namespace opensu::ui {

void Notices::add(Notice notice) {
    if (!notice.subject.empty()) {
        if (holding_ && !over_ && shown_.subject == notice.subject) {
            shown_ = std::move(notice);
            again_ = true;
            return;
        }
        const auto same = std::ranges::find(waiting_, notice.subject, &Notice::subject);
        if (same != waiting_.end()) {
            *same = std::move(notice);
            return;
        }
    }
    waiting_.push_back(std::move(notice));
}

void Notices::drop(std::string_view subject) {
    std::erase_if(waiting_, [subject](const Notice& each) {
        return each.subject == subject;
    });
    over_ = over_ || (holding_ && shown_.subject == subject);
}

void Notices::tick(Clock::time_point now) {
    if (std::exchange(again_, false)) {
        shownAt_ = now;
    }
    if (holding_ && (std::exchange(over_, false) || now - shownAt_ >= shown_.hold)) {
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

} // namespace opensu::ui
