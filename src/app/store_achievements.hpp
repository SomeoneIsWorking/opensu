// store_achievements — the achievements of GOG's and Epic's games, asked of the store when a game's
// page wants them, now and then while it is played and once more after it, and kept in one file a
// game, which the page and the notice read as they read the built-in runner's. The asking runs on
// its own worker; a store that cannot be asked leaves the file as it was.
#pragma once

#include <chrono>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <map>
#include <mutex>
#include <stop_token>
#include <string>
#include <thread>

#include "library/epic_achievements.hpp"
#include "library/game.hpp"
#include "library/gog_auth.hpp"
#include "net/web_client.hpp"

namespace opensu::app {

class StoreAchievements {
  public:
    using Clock = std::chrono::steady_clock;

    struct Setup {
        /// Where the lists are kept.
        std::filesystem::path folder;
        /// openSU's data dir, which holds the GOG sign-in.
        std::filesystem::path dataDir;
        library::epic::AchievementHost epic;
        library::gog::Endpoints gog{};
    };

    /// How old an answer may be for a page, and while its game is played.
    static constexpr std::chrono::minutes forPage{10};
    static constexpr std::chrono::minutes whilePlayed{3};

    explicit StoreAchievements(Setup setup);
    ~StoreAchievements();
    StoreAchievements(const StoreAchievements&) = delete;
    StoreAchievements& operator=(const StoreAchievements&) = delete;
    StoreAchievements(StoreAchievements&&) = delete;
    StoreAchievements& operator=(StoreAchievements&&) = delete;

    /// Whether `game`'s achievements are its store's to tell: an installed GOG or Epic game.
    [[nodiscard]] static bool serves(const library::Game& game);
    [[nodiscard]] std::filesystem::path fileOf(const library::Game& game) const;
    /// Asks its store for `game`'s unless it was asked within `age`.
    void ask(const library::Game& game, Clock::duration age, Clock::time_point now = Clock::now());

  private:
    void run(const std::stop_token& stop);
    void fetch(const std::stop_token& stop, const library::Game& game) const;

    Setup setup_;
    net::WebClient web_;
    std::mutex mutex_;
    std::condition_variable_any wake_;
    std::deque<library::Game> queue_;
    std::map<std::string, Clock::time_point> asked_;
    /// Last, so the worker stops before anything it uses is destroyed.
    std::jthread worker_;
};

} // namespace opensu::app
