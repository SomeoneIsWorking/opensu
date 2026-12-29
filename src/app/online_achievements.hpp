// online_achievements — the achievements of GOG's and Epic's games, asked of the store, of a
// plugin's games, asked of the plugin, and of ROMs, asked of RetroAchievements: when a game's page
// wants them, now and then while it is played and once more after it. Each game's are kept in one
// file, a ROM's in the one the built-in runner writes, which the page and the notice read. The
// asking runs on its own worker; a service that cannot be asked leaves the file as it was.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include "achievements/achievement.hpp"
#include "library/epic_achievements.hpp"
#include "library/game.hpp"
#include "library/gog_auth.hpp"
#include "library/retro_achievements.hpp"
#include "net/web_client.hpp"
#include "observe/observable.hpp"
#include "plugin/program/client.hpp"

namespace opensu::app {

class OnlineAchievements {
  public:
    using Clock = std::chrono::steady_clock;

    struct Setup {
        /// Where the lists are kept.
        std::filesystem::path folder;
        /// openSU's data dir, which holds the GOG sign-in.
        std::filesystem::path dataDir;
        library::epic::AchievementHost epic;
        library::gog::Endpoints gog{};
        /// The client of the plugin a source is; null for another source and while it is off.
        std::function<std::shared_ptr<const plugin::program::Client>(library::Source)> pluginOf{};
        /// The player's RetroAchievements sign-in, asked on any thread; nothing while signed out.
        std::function<std::optional<library::retro_achievements::Login>()> retroLogin;
        /// Replaces RetroAchievements' own server; empty for its own.
        std::string retroServer{};
    };

    /// How old an answer may be for a page, and while its game is played.
    static constexpr std::chrono::minutes forPage{10};
    static constexpr std::chrono::minutes whilePlayed{3};

    explicit OnlineAchievements(Setup setup);
    ~OnlineAchievements();
    OnlineAchievements(const OnlineAchievements&) = delete;
    OnlineAchievements& operator=(const OnlineAchievements&) = delete;
    OnlineAchievements(OnlineAchievements&&) = delete;
    OnlineAchievements& operator=(OnlineAchievements&&) = delete;

    /// Whether `game`'s achievements are its store's to tell: an installed GOG or Epic game, or
    /// one of a plugin that asks its store.
    [[nodiscard]] bool serves(const library::Game& game) const;
    /// Where a store's or an own game's list is kept; an own game writes its own there.
    [[nodiscard]] std::filesystem::path fileOf(const library::Game& game) const;
    /// Asks its store for `game`'s unless it was asked within `age`.
    void ask(const library::Game& game, Clock::duration age, Clock::time_point now = Clock::now());
    /// Asks RetroAchievements for the ROM `game`'s, to keep in `file`, unless it was asked within
    /// `age`; nothing while the player is signed out.
    void askRom(const library::Game& game, const std::filesystem::path& file, Clock::duration age,
                Clock::time_point now = Clock::now());

    /// Counts the lists kept since the start, as of the last `service`.
    [[nodiscard]] const observe::Observable<std::uint64_t>& kept() const noexcept {
        return kept_;
    }
    /// Tells of the lists the worker kept; once a frame.
    void service() {
        kept_.set(written_.load());
    }

  private:
    struct Wanted {
        library::Game game;
        std::filesystem::path file;
        /// Who asks the store; null where openSU does.
        std::shared_ptr<const plugin::program::Client> plugin{};
    };

    /// The plugin that tells `source`'s achievements; null without one.
    [[nodiscard]] std::shared_ptr<const plugin::program::Client>
    pluginFor(library::Source source) const;

    /// Queues `wanted` unless `key` was asked within `age`.
    void post(std::string key, Wanted wanted, Clock::duration age, Clock::time_point now);
    void run(const std::stop_token& stop);
    void fetch(const std::stop_token& stop, const Wanted& wanted);
    /// What RetroAchievements answers, with the times `wanted.file` already has for those its
    /// answer has none for.
    [[nodiscard]] std::vector<achievements::Achievement> askRetro(const std::stop_token& stop,
                                                                  const Wanted& wanted) const;

    Setup setup_;
    net::WebClient web_;
    std::mutex mutex_;
    std::condition_variable_any wake_;
    std::deque<Wanted> queue_;
    std::map<std::string, Clock::time_point> asked_;
    /// The lists the worker wrote.
    std::atomic<std::uint64_t> written_{0};
    observe::Observable<std::uint64_t> kept_;
    /// Last, so the worker stops before anything it uses is destroyed.
    std::jthread worker_;
};

} // namespace opensu::app
