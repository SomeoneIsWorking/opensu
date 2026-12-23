#include "achievements_controller.hpp"

#include <algorithm>
#include <memory>
#include <utility>

#include "achievements_screen.hpp"

namespace opensu::app {
namespace {

using achievements::Achievement;

const gpu2d::ui::Screen* pageIn(const gpu2d::ui::Navigator& navigator) {
    for (const gpu2d::ui::Screen* screen : navigator.screens()) {
        if (dynamic_cast<const AchievementsScreen*>(screen) != nullptr) {
            return screen;
        }
    }
    return nullptr;
}

} // namespace

std::string achievementsText(const GameAchievements& achievements) {
    return std::to_string(achievements.unlocked) + " of " +
           std::to_string(achievements.list.size()) + " unlocked";
}

AchievementsController::AchievementsController(Parts parts) : parts_{std::move(parts)} {
}

std::optional<std::string> AchievementsController::summary(const library::Game& game) const {
    const std::optional<AchievementSource> source = parts_.sourceOf(game);
    if (!source) {
        return std::nullopt;
    }
    const GameAchievements& achievements = parts_.book.of(*source);
    return achievements.list.empty() ? std::nullopt : std::optional{achievementsText(achievements)};
}

void AchievementsController::take(const AchievementSource& source) {
    const GameAchievements& known = parts_.book.of(source);
    if (known.reading == view_.achievements.reading) {
        return;
    }
    GameAchievements next = known;
    std::ranges::stable_sort(next.list, [](const Achievement& one, const Achievement& other) {
        return one.unlocked.value_or(-1) > other.unlocked.value_or(-1);
    });
    view_.achievements = std::move(next);
    ++revision_;
}

void AchievementsController::open(const library::Game& game) {
    const std::optional<AchievementSource> source = parts_.sourceOf(game);
    if (isOpen() || !source) {
        return;
    }
    parts_.sounds.play(audio::Effect::Open);
    view_ = AchievementsView{.source = source, .game = game.title};
    ++revision_;
    take(*source);
    parts_.navigator.push(
        std::make_unique<AchievementsScreen>(*this, parts_.chrome, parts_.images));
}

void AchievementsController::close() {
    if (const gpu2d::ui::Screen* page = pageIn(parts_.navigator)) {
        parts_.sounds.play(audio::Effect::Close);
        parts_.navigator.closeFrom(*page);
    }
}

bool AchievementsController::isOpen() const {
    return pageIn(parts_.navigator) != nullptr;
}

void AchievementsController::service() {
    if (!view_.source) {
        return;
    }
    if (!isOpen()) {
        parts_.pictures.forget();
        view_ = {};
        ++revision_;
        return;
    }
    take(*view_.source);
}

std::filesystem::path AchievementsController::picture(const Achievement& achievement) const {
    const std::string& locked = achievement.lockedPicture;
    return parts_.pictures.want(achievement.unlocked || locked.empty() ? achievement.picture
                                                                       : locked);
}

bool AchievementsController::covered(const Achievement& achievement) const {
    return achievement.secret && !achievement.unlocked && !view_.shown.contains(achievement.id);
}

void AchievementsController::uncover(const std::string& id) {
    if (view_.shown.insert(id).second) {
        ++revision_;
    }
}

} // namespace opensu::app
