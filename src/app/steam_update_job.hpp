// steam_update_job — one Steam update asked for, as an `InstallJob` so it shares the one-at-a-time
// rule and the Downloads page: Steam updates its games itself, so the job starts the pending
// update as Steam's library Update button does (`steam::DownloadControl::moveToTop`), follows it in
// Steam's queue and ends with how Steam says it went, by the app's manifest.
#pragma once

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <utility>

#include "install_job.hpp"
#include "library/steam.hpp"
#include "steam/download_control.hpp"

namespace opensu::app {

/// How a Steam update is followed.
struct SteamUpdatePace {
    /// How often Steam's queue is read.
    std::chrono::milliseconds poll{std::chrono::seconds{1}};
    /// How long an update still pending may be off Steam's queue before Steam has dropped it.
    std::chrono::milliseconds dropped{std::chrono::seconds{10}};
};

class SteamUpdateJob final : public InstallJob {
  public:
    /// Where Steam has the update now.
    struct Look {
        /// How far it is while it is on Steam's queue, running or waiting its turn; nothing off it.
        std::optional<double> queued;
        /// What the app's manifest says; nothing once the app is gone.
        std::optional<library::steam::AppUpdate> app;
    };

    struct Hooks {
        /// Whether Steam runs and can be asked.
        std::function<bool()> ready;
        std::function<Look(const std::string& appId)> look;
    };

    SteamUpdateJob(Hooks hooks, steam::DownloadControl& control, SteamUpdatePace pace = {})
        : hooks_{std::move(hooks)}, control_{control}, pace_{pace} {
    }
    ~SteamUpdateJob();

    /// The next run verifies the game's files rather than starting its update. Call before
    /// start(), while idle.
    void setVerify(bool verify) {
        verify_ = verify;
    }

  private:
    void run(const std::stop_token& stop, const std::string& appId) override;
    /// Follows the update Steam took until it is applied or Steam drops it.
    void follow(const std::stop_token& stop, const std::string& appId);

    Hooks hooks_;
    steam::DownloadControl& control_;
    SteamUpdatePace pace_;
    bool verify_{false};
};

} // namespace opensu::app
