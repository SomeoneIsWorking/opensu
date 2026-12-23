// steam_achievements — a Steam game's achievements as Steam's own files hold them: the schema
// (`UserGameStatsSchema_<app>.bin`: names, texts, pictures) and the player's values
// (`UserGameStats_<account>_<app>.bin`: which are unlocked, and when). The Steam client keeps both
// in `appcache/stats`, so they are read with no sign-in and no network, as they last were.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::library {

struct Achievement {
    /// The game's own name for it.
    std::string id;
    std::string title;
    std::string text;
    /// Steam keeps its text to itself until it is unlocked.
    bool secret{false};
    /// Its picture's address, unlocked and locked; empty when it has none.
    std::string picture;
    std::string lockedPicture;
    /// When it was unlocked, in seconds since 1970, 0 when Steam does not say; nothing while
    /// locked.
    std::optional<std::int64_t> unlocked;

    bool operator==(const Achievement&) const = default;
};

/// The two files of one app. fumarole keeps the same two for the games it plays.
struct AchievementFiles {
    std::filesystem::path schema;
    /// The values of the account that played last; empty when none has any.
    std::filesystem::path values;
    std::filesystem::file_time_type changed{};

    bool operator==(const AchievementFiles&) const = default;
};

/// Where a Steam install keeps them.
[[nodiscard]] std::filesystem::path statsFolder(const std::filesystem::path& steamRoot);

/// The files of the app `appId` in `folders`: the newest values with a schema of any of them;
/// nothing when none holds its schema.
[[nodiscard]] std::optional<AchievementFiles>
achievementFiles(const std::vector<std::filesystem::path>& folders, std::string_view appId);

/// The achievements of the app `appId` in the schema's order; none when it has none or `files`
/// cannot be read.
[[nodiscard]] std::vector<Achievement> readAchievements(const AchievementFiles& files,
                                                        std::string_view appId);

} // namespace opensu::library
