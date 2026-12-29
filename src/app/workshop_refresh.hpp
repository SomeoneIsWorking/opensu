// workshop_refresh — the Workshop items of the games fumarole starts, kept current in the
// background as Steam keeps them: a game's items are brought to the account's subscriptions once a
// day and after it was played, one game at a time, and never while a game runs.
#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <optional>
#include <set>
#include <vector>

#include "workshop_service.hpp"

namespace opensu::app {

class WorkshopRefresh {
  public:
    using Clock = WorkshopService::Clock;

    /// How long a game's record counts as current.
    static constexpr std::chrono::hours dueAfter{24};
    /// How often the records are looked at.
    static constexpr std::chrono::minutes lookEvery{10};

    /// The Steam apps installed through fumarole.
    using Apps = std::function<std::vector<std::uint32_t>()>;

    /// fumarole's records are in `dataDir`.
    WorkshopRefresh(WorkshopService& service, std::filesystem::path dataDir, Apps apps)
        : service_{service}, dataDir_{std::move(dataDir)}, apps_{std::move(apps)} {
    }

    /// `app` was played: fumarole may have recorded new subscriptions at its start.
    void played(std::uint32_t app);
    /// Starts the next refresh due, while `idle`. Main loop only.
    void service(Clock::time_point now, bool idle);

  private:
    /// Queues every app whose record is due.
    void look();

    WorkshopService& service_;
    std::filesystem::path dataDir_;
    Apps apps_;
    std::deque<std::uint32_t> due_;
    /// Asked already in this round of a day, so a failure is not asked again at once.
    std::set<std::uint32_t> asked_;
    std::optional<std::uint32_t> running_;
    std::optional<Clock::time_point> looked_;
    std::optional<Clock::time_point> roundFrom_;
};

} // namespace opensu::app
