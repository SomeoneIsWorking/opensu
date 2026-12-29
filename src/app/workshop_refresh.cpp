#include "workshop_refresh.hpp"

#include <algorithm>

#include "library/fumarole_installs.hpp"
#include "library/fumarole_workshop.hpp"
#include "lucent/log.h"

namespace opensu::app {

namespace workshop = library::fumarole::workshop;

void WorkshopRefresh::played(std::uint32_t app) {
    if (std::ranges::find(due_, app) == due_.end()) {
        due_.push_front(app);
    }
}

void WorkshopRefresh::look() {
    for (const std::uint32_t app : apps_()) {
        const std::optional<std::chrono::seconds> age = workshop::recordAge(dataDir_, app);
        if (age && *age >= dueAfter && !asked_.contains(app) &&
            std::ranges::find(due_, app) == due_.end()) {
            due_.push_back(app);
        }
    }
}

void WorkshopRefresh::service(Clock::time_point now, bool idle) {
    const WorkshopService::Jobs& jobs = service_.jobs().get();
    if (running_) {
        const auto job = jobs.find(*running_);
        if (job != jobs.end() && job->second.running) {
            return;
        }
        // Another sign-in now would be refused as well.
        if (job != jobs.end() && job->second.ended &&
            (job->second.ended->error == library::fumarole::signInsRefusedWords ||
             job->second.ended->error == library::fumarole::signInEndedWords)) {
            asked_.insert(due_.begin(), due_.end());
            due_.clear();
        }
        running_.reset();
    }
    if (!idle) {
        return;
    }
    if (!roundFrom_ || now - *roundFrom_ >= dueAfter) {
        roundFrom_ = now;
        asked_.clear();
    }
    if (!looked_ || now - *looked_ >= lookEvery) {
        looked_ = now;
        look();
    }
    while (!due_.empty()) {
        const std::uint32_t app = due_.front();
        due_.pop_front();
        const auto job = jobs.find(app);
        if (!workshop::hasRecord(dataDir_, app) || (job != jobs.end() && job->second.running)) {
            continue;
        }
        lucent::info("workshop", "bringing the items of {} up to date in the background", app);
        asked_.insert(app);
        running_ = app;
        service_.sync(app);
        return;
    }
}

} // namespace opensu::app
