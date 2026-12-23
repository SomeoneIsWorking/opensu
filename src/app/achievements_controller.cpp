#include "achievements_controller.hpp"

#include <algorithm>
#include <memory>
#include <utility>

#include "achievements_screen.hpp"

namespace opensu::app {
namespace {

using library::Achievement;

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

AchievementsController::AchievementsController(Parts parts) : parts_{parts} {
}

std::optional<std::string> AchievementsController::summary(const library::Game& game) const {
    const std::optional<std::uint32_t> app = library::steamAppOf(game);
    if (!app) {
        return std::nullopt;
    }
    const GameAchievements& achievements = parts_.book.of(*app);
    return achievements.list.empty() ? std::nullopt : std::optional{achievementsText(achievements)};
}

void AchievementsController::take(std::uint32_t app) {
    const GameAchievements& known = parts_.book.of(app);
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
    const std::optional<std::uint32_t> app = library::steamAppOf(game);
    if (isOpen() || !app) {
        return;
    }
    parts_.sounds.play(audio::Effect::Open);
    view_ = AchievementsView{.app = *app, .game = game.title};
    ++revision_;
    take(*app);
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
    if (view_.app == 0) {
        return;
    }
    if (!isOpen()) {
        parts_.pictures.forget();
        view_ = {};
        ++revision_;
        return;
    }
    take(view_.app);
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
