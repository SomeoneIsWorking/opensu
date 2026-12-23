#include "achievement_book.hpp"

#include <algorithm>
#include <string>
#include <system_error>
#include <utility>

#include "achievements/achievement_file.hpp"

namespace opensu::app {
namespace {

/// The files are looked at again this long after the last look.
constexpr std::chrono::seconds checkEvery{2};

} // namespace

AchievementBook::AchievementBook(std::vector<std::filesystem::path> folders)
    : folders_{std::move(folders)} {
}

std::optional<library::AchievementFiles>
AchievementBook::filesOf(const AchievementSource& source) const {
    if (source.file.empty()) {
        return library::achievementFiles(folders_, std::to_string(source.app));
    }
    std::error_code missing;
    const std::filesystem::file_time_type changed =
        std::filesystem::last_write_time(source.file, missing);
    if (missing) {
        return std::nullopt;
    }
    return library::AchievementFiles{
        .schema = source.file, .values = source.file, .changed = changed};
}

const GameAchievements& AchievementBook::of(const AchievementSource& source) {
    const auto now = std::chrono::steady_clock::now();
    const auto [at, added] = entries_.try_emplace(source);
    Entry& entry = at->second;
    if (!added && now - entry.checked < checkEvery) {
        return entry.achievements;
    }
    entry.checked = now;
    std::optional<library::AchievementFiles> files = filesOf(source);
    if (files == entry.files) {
        return entry.achievements;
    }
    entry.files = std::move(files);
    entry.achievements = GameAchievements{.reading = entry.achievements.reading + 1};
    if (entry.files) {
        entry.achievements.list =
            source.file.empty()
                ? library::readAchievements(*entry.files, std::to_string(source.app))
                : achievements::readAchievements(source.file);
        entry.achievements.unlocked = static_cast<std::size_t>(std::ranges::count_if(
            entry.achievements.list, [](const achievements::Achievement& one) {
                return one.unlocked.has_value();
            }));
    }
    return entry.achievements;
}

void AchievementBook::lookAgain() {
    for (auto& [source, entry] : entries_) {
        entry.checked = {};
    }
}

} // namespace opensu::app
