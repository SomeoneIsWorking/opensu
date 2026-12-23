// achievement_watch — the achievements the game being played unlocks, told as they come: those the
// files hold as unlocked since it started. Ones unlocked before, here or elsewhere, stay quiet
// though the files only learn of them now.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "achievement_book.hpp"
#include "ui/unlock_notice.hpp"

namespace opensu::app {

class AchievementWatch {
  public:
    struct Hooks {
        /// Shows one over the game.
        std::function<void(ui::Unlock unlock)> show;
        /// The picture at an address as a file, empty until it is here; and whether it still comes.
        std::function<std::filesystem::path(const std::string& url)> picture;
        std::function<bool(const std::string& url)> loading;
    };

    AchievementWatch(AchievementBook& book, Hooks hooks);

    /// Follows the game whose achievements are at `playing`, nothing while no game that has
    /// achievements is played; `now` in seconds since 1970. Main loop only.
    void service(std::optional<AchievementSource> playing, std::int64_t now);

  private:
    void start(std::optional<AchievementSource> playing, std::int64_t now);

    AchievementBook& book_;
    Hooks hooks_;
    std::optional<AchievementSource> playing_;
    std::int64_t started_{0};
    std::uint64_t reading_{0};
    /// The ids already unlocked or told.
    std::set<std::string> known_;
    /// Those that wait for their picture.
    std::vector<achievements::Achievement> waiting_;
};

} // namespace opensu::app
