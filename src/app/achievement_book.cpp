#include "achievement_book.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace opensu::app {
namespace {

/// The files are looked at again this long after the last look.
constexpr std::chrono::seconds checkEvery{2};

} // namespace

AchievementBook::AchievementBook(std::vector<std::filesystem::path> folders)
    : folders_{std::move(folders)} {
}

const GameAchievements& AchievementBook::of(std::uint32_t app) {
    const auto now = std::chrono::steady_clock::now();
    const auto [at, added] = entries_.try_emplace(app);
    Entry& entry = at->second;
    if (!added && now - entry.checked < checkEvery) {
        return entry.achievements;
    }
    entry.checked = now;
    const std::string id = std::to_string(app);
    std::optional<library::AchievementFiles> files = library::achievementFiles(folders_, id);
    if (files == entry.files) {
        return entry.achievements;
    }
    entry.files = std::move(files);
    entry.achievements = GameAchievements{.reading = entry.achievements.reading + 1};
    if (entry.files) {
        entry.achievements.list = library::readAchievements(*entry.files, id);
        entry.achievements.unlocked = static_cast<std::size_t>(
            std::ranges::count_if(entry.achievements.list, [](const library::Achievement& one) {
                return one.unlocked.has_value();
            }));
    }
    return entry.achievements;
}

} // namespace opensu::app
