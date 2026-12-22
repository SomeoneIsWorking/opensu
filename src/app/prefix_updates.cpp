#include "prefix_updates.hpp"

#include <chrono>

#include "lucent/log.h"

namespace opensu::app {

void PrefixUpdates::service() {
    if (!allowed_ || !due_ || running_ || hooks_.busy()) {
        return;
    }
    due_ = false;
    std::vector<library::wine::PrefixUpdate> outdated = hooks_.outdated();
    std::erase_if(outdated, [this](const library::wine::PrefixUpdate& found) {
        return !tried_.emplace(found.prefix.string(), found.runner.proton.string()).second;
    });
    if (outdated.empty()) {
        return;
    }
    const std::vector<std::string> pads = hooks_.padEnvironment();
    for (library::wine::PrefixUpdate& found : outdated) {
        std::vector<std::string>& environment = found.session.environment;
        environment.insert(environment.end(), pads.begin(), pads.end());
    }
    running_ = true;
    worker_ = std::jthread{[this, outdated = std::move(outdated)](const std::stop_token& stop) {
        for (const library::wine::PrefixUpdate& found : outdated) {
            if (!stop.stop_requested()) {
                update(found, stop);
            }
        }
        running_ = false;
    }};
}

void PrefixUpdates::update(const library::wine::PrefixUpdate& outdated,
                           const std::stop_token& stop) {
    lucent::info("wine", "updating {} from {} to {}", outdated.prefix.string(),
                 outdated.from.filename().string(), outdated.runner.name);
    const auto began = std::chrono::steady_clock::now();
    std::string failure;
    if (!sessions_.join(outdated.session, failure, stop)) {
        lucent::warn("wine", "{} is not updated: {}", outdated.prefix.string(), failure);
        return;
    }
    const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - began);
    lucent::info("wine", "{} is up to date for {} after {} ms", outdated.prefix.string(),
                 outdated.runner.name, took.count());
    sessions_.leave(outdated.session);
}

} // namespace opensu::app
