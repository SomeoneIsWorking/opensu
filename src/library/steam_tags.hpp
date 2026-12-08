// steam_tags — the store tags of the Steam games Painted Wall shows, most voted first, as Steam's
// public `GetItems` gives them, and the tags' names from its `GetTagList`, asked in the background
// and kept in a file between runs. Auto's touch layout reads a game's genre from them, and the
// automatic folders hold the games carrying a tag (`Game::tags`).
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

namespace paintedwall::library {

class SteamTags {
  public:
    /// Kept in `file`, asked of the `GetItems` at `itemsApi` and the `GetTagList` at `tagListApi`.
    SteamTags(std::filesystem::path file, std::string itemsApi, std::string tagListApi);
    ~SteamTags();
    SteamTags(const SteamTags&) = delete;
    SteamTags& operator=(const SteamTags&) = delete;
    SteamTags(SteamTags&&) = delete;
    SteamTags& operator=(SteamTags&&) = delete;

    /// Asks for the tags of every app of `games` not known yet, and for the tags' names once.
    void want(const std::vector<Game>& games);
    /// `app`'s tags, most voted first; nothing until they arrived.
    [[nodiscard]] std::optional<std::vector<std::uint32_t>> of(std::uint32_t app) const;
    /// Sets each Steam game's `tags` to those known.
    void apply(std::vector<Game>& games) const;
    /// Every tag's name by its id; empty until they arrived.
    [[nodiscard]] std::map<std::uint32_t, std::string> names() const;
    /// Grows each time tags or names arrive.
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
    std::map<std::uint32_t, std::vector<std::uint32_t>> known_;
    std::map<std::uint32_t, std::string> names_;
    std::set<std::uint32_t> wanted_;
    /// The names are asked for: once a run while none are known.
    bool namesWanted_{false};
    bool namesAsked_{false};
    std::atomic<std::uint64_t> arrivals_{0};
    /// Last, so it is stopped and joined before the rest goes.
    std::jthread worker_;
};

} // namespace paintedwall::library
