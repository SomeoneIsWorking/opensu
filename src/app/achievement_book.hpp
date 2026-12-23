// achievement_book — the achievements of the Steam games asked about, read from the files Steam and
// fumarole keep and read again once those change, so a row and a page may ask on every build.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <vector>

#include "library/steam_achievements.hpp"

namespace opensu::app {

struct GameAchievements {
    std::vector<library::Achievement> list{};
    std::size_t unlocked{0};
    /// Grows each time the files are read again.
    std::uint64_t reading{0};

    bool operator==(const GameAchievements&) const = default;
};

class AchievementBook {
  public:
    /// Reads the files in `folders`.
    explicit AchievementBook(std::vector<std::filesystem::path> folders);

    /// The achievements of the Steam app `app`; an empty list when none are known.
    [[nodiscard]] const GameAchievements& of(std::uint32_t app);

  private:
    struct Entry {
        std::optional<library::AchievementFiles> files;
        std::chrono::steady_clock::time_point checked;
        GameAchievements achievements;
    };

    std::vector<std::filesystem::path> folders_;
    std::map<std::uint32_t, Entry> entries_;
};

} // namespace opensu::app
