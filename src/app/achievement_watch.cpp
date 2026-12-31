#include "achievement_watch.hpp"

#include <utility>

namespace opensu::app {

using achievements::Achievement;

AchievementWatch::AchievementWatch(AchievementBook& book, Hooks hooks)
    : book_{book}, hooks_{std::move(hooks)} {
}

void AchievementWatch::start(std::optional<AchievementSource> playing, std::int64_t now) {
    playing_ = std::move(playing);
    started_ = now;
    known_.clear();
    waiting_.clear();
    if (!playing_) {
        return;
    }
    const GameAchievements& achievements = book_.of(*playing_);
    reading_ = achievements.reading;
    for (const Achievement& one : achievements.list) {
        if (one.unlocked) {
            known_.insert(one.id);
        }
    }
}

void AchievementWatch::service(std::optional<AchievementSource> playing, std::int64_t now) {
    if (playing != playing_) {
        start(std::move(playing), now);
    }
    if (!playing_) {
        return;
    }
    const GameAchievements& achievements = book_.of(*playing_);
    if (achievements.reading != reading_) {
        reading_ = achievements.reading;
        for (const Achievement& one : achievements.list) {
            if (one.unlocked && known_.insert(one.id).second && *one.unlocked >= started_) {
                waiting_.push_back(one);
            }
        }
    }
    std::erase_if(waiting_, [this](const Achievement& one) {
        std::filesystem::path picture = hooks_.picture(one.picture);
        if (picture.empty() && hooks_.loading(one.picture)) {
            return false;
        }
        hooks_.show(ui::Notice{.heading = "Achievement unlocked",
                               .title = one.title,
                               .text = one.text,
                               .picture = std::move(picture)});
        return true;
    });
}

} // namespace opensu::app
