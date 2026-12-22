#include "steam_update_job.hpp"

#include <thread>

#include "launch/launch_progress.hpp"
#include "lucent/log.h"

namespace opensu::app {
namespace {

/// Why Steam dropped an update, from its EAppUpdateError.
std::string whyDropped(long long result) {
    constexpr long long noSubscription = 5;
    constexpr long long noConnection = 6;
    constexpr long long timedOut = 7;
    constexpr long long missingKey = 8;
    constexpr long long diskRead = 10;
    constexpr long long diskWrite = 11;
    constexpr long long diskFull = 12;
    switch (result) {
    case noSubscription:
    case missingKey:
        return "this Steam account has no licence for it. A free game or demo gets one from its "
               "page in the Steam store";
    case noConnection:
    case timedOut:
        return "Steam cannot reach its servers";
    case diskRead:
        return "Steam cannot read the game's drive";
    case diskWrite:
        return "Steam cannot write to the game's drive";
    case diskFull:
        return "the game's drive is full";
    case 0:
        return "Steam took it off its download queue";
    default:
        return "Steam stopped it with error " + std::to_string(result);
    }
}

} // namespace

SteamUpdateJob::~SteamUpdateJob() {
    halt();
}

void SteamUpdateJob::run(const std::stop_token& stop, const std::string& appId) {
    if (!hooks_.ready()) {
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
    if (verify_) {
        post(Report{.line = "Steam is checking " + title() + "'s files.", .finished = true});
        return;
    }
    follow(stop, appId);
}

void SteamUpdateJob::follow(const std::stop_token& stop, const std::string& appId) {
    auto lastQueued = std::chrono::steady_clock::now();
    while (!stop.stop_requested()) {
        if (!hooks_.ready()) {
            post(Report{.finished = true, .failure = "Steam is not running"});
            return;
        }
        const Look look = hooks_.look(appId);
        if (!look.app) {
            post(Report{.finished = true, .failure = "Steam no longer has it installed"});
            return;
        }
        if (look.queued) {
            lastQueued = std::chrono::steady_clock::now();
            post(Report{
                .line = launch::describe(launch::LaunchProgress{
                    .stage = launch::LaunchProgress::Stage::Installing, .fraction = *look.queued}),
                .fraction = look.queued});
        } else if (!look.app->pending) {
            lucent::info("steam", "{}: update applied", title());
            post(Report{.finished = true});
            return;
        } else if (std::chrono::steady_clock::now() - lastQueued > pace_.dropped) {
            lucent::warn("steam", "{}: Steam dropped the update, result {}", title(),
                         look.app->result);
            post(Report{.finished = true, .failure = whyDropped(look.app->result)});
            return;
        }
        std::this_thread::sleep_for(pace_.poll);
    }
}

} // namespace opensu::app
