// achievement_book — the achievements of the games asked about, read from the files Steam, fumarole
// and openSU itself keep and read again once those change, so a row and a page may ask on
// every build.
#pragma once

#include <chrono>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <vector>

#include "achievements/achievement.hpp"
#include "library/steam_achievements.hpp"

namespace opensu::app {

/// Where a game's achievements are read: Steam's files of an app, or a file of openSU's own.
struct AchievementSource {
    /// The Steam app; 0 for a file.
    std::uint32_t app{0};
    /// A list as `achievements::writeAchievements` writes it; empty for a Steam app.
    std::filesystem::path file{};

    auto operator<=>(const AchievementSource&) const = default;
};

struct GameAchievements {
    std::vector<achievements::Achievement> list{};
    std::size_t unlocked{0};
    /// Grows each time the files are read again.
    std::uint64_t reading{0};

    bool operator==(const GameAchievements&) const = default;
};

class AchievementBook {
  public:
    /// Reads the Steam apps' files in `folders`.
    explicit AchievementBook(std::vector<std::filesystem::path> folders);

    /// The achievements at `source`; an empty list when none are known.
    [[nodiscard]] const GameAchievements& of(const AchievementSource& source);
    /// Looks at the files at the next `of`, however short ago the last look was.
    void lookAgain();

  private:
    struct Entry {
        std::optional<library::AchievementFiles> files;
        std::chrono::steady_clock::time_point checked;
        GameAchievements achievements;
    };

    /// The files of `source` as they are now, openSU's one as both.
    [[nodiscard]] std::optional<library::AchievementFiles>
    filesOf(const AchievementSource& source) const;

    std::vector<std::filesystem::path> folders_;
    std::map<AchievementSource, Entry> entries_;
};

} // namespace opensu::app
