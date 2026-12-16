#include "steam_update_job.hpp"

#include "lucent/log.h"

namespace opensu::app {

SteamUpdateJob::~SteamUpdateJob() {
    halt();
}

void SteamUpdateJob::run(const std::stop_token& stop, const std::string& appId) {
    if (!ready_()) {
        post(Report{.finished = true, .failure = "Steam is not running"});
        return;
    }
    post(Report{.line = "Asking Steam"});
    std::string refused = verify_ ? control_.validate(appId) : control_.moveToTop(appId);
    if (stop.stop_requested()) {
        return;
    }
    if (!refused.empty()) {
        post(Report{.finished = true, .failure = std::move(refused)});
        return;
    }
    lucent::info("steam", "{}: {} queued", title(), verify_ ? "verify" : "update");
    post(Report{.line = verify_ ? "Steam is checking " + title() + "'s files."
                                : "Steam has " + title() + "'s update in its download queue.",
                .finished = true});
}

} // namespace opensu::app
