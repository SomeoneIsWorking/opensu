// achievement_file — a game's achievements kept in a file of openSU's own: a ROM's, which the
// built-in runner leaves beside its saves, and a store's answer, for the shell to show while the
// game runs and after.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "achievement.hpp"

namespace opensu::achievements {

/// Where a ROM's are: `<folder>/<rom stem>.achievements.json`.
[[nodiscard]] std::filesystem::path romAchievementsFile(const std::filesystem::path& folder,
                                                        const std::filesystem::path& rom);

/// Writes `list` whole; false with `error` when it cannot.
[[nodiscard]] bool writeAchievements(const std::filesystem::path& file,
                                     const std::vector<Achievement>& list, std::string& error);

/// The list in `file`; empty when there is none or it cannot be read, the latter logged.
[[nodiscard]] std::vector<Achievement> readAchievements(const std::filesystem::path& file);

} // namespace opensu::achievements
