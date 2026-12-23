// steam_facts — what Steam's public `GetItems` says of the Steam games openSU shows: their store
// tags, most voted first, who made them, when they came out and whether they have a Workshop; and
// the tags' names from its `GetTagList`. Asked in the background and kept in a file between runs.
// Auto's touch layout reads a game's genre from the tags, the automatic folders hold the games
// carrying one (`Game::tags`), and a game's page says its maker and year.
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include "library/game.hpp"
#include "net/web_client.hpp"

namespace opensu::library {

class SteamFacts {
  public:
    struct App {
        /// Most voted first.
        std::vector<std::uint32_t> tags{};
        /// Empty when Steam names none.
        std::string developer{};
        /// 0 when it has no date.
        int year{0};
        bool workshop{false};

        bool operator==(const App&) const = default;
    };

    /// Kept in `file`, asked of the `GetItems` at `itemsApi` and the `GetTagList` at `tagListApi`.
    SteamFacts(std::filesystem::path file, std::string itemsApi, std::string tagListApi);
    ~SteamFacts();
    SteamFacts(const SteamFacts&) = delete;
    SteamFacts& operator=(const SteamFacts&) = delete;
    SteamFacts(SteamFacts&&) = delete;
    SteamFacts& operator=(SteamFacts&&) = delete;

    /// Asks for the facts of every app of `games` not known yet, and for the tags' names once.
    void want(const std::vector<Game>& games);
    /// What is known of `app`; nothing until it arrived.
    [[nodiscard]] std::optional<App> of(std::uint32_t app) const;
    /// Sets each Steam game's `tags`, `developer`, `releaseYear` and `workshop` to those known.
    void apply(std::vector<Game>& games) const;
    /// Every tag's name by its id; empty until they arrived.
    [[nodiscard]] std::map<std::uint32_t, std::string> names() const;
    /// Grows each time facts or names arrive.
    [[nodiscard]] std::uint64_t arrivals() const noexcept {
        return arrivals_.load();
    }

  private:
    void run(const std::stop_token& stop);
    /// Asks `GetTagList` for the names. Worker thread.
    void fetchNames(const std::stop_token& stop);
    void save() const;

    std::filesystem::path file_;
    std::string itemsApi_;
    std::string tagListApi_;
    net::WebClient web_;
    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    std::map<std::uint32_t, App> known_;
    std::map<std::uint32_t, std::string> names_;
    std::set<std::uint32_t> wanted_;
    /// The names are asked for: once a run while none are known.
    bool namesWanted_{false};
    bool namesAsked_{false};
    std::atomic<std::uint64_t> arrivals_{0};
    /// Last, so it is stopped and joined before the rest goes.
    std::jthread worker_;
};

} // namespace opensu::library
