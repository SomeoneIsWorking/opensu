#include "prefix_updates.hpp"

#include <chrono>

#include "lucent/log.h"

#include "library/lutris_prefix.hpp"

namespace opensu::app {

void PrefixUpdates::service() {
    if (!allowed_ || !due_ || running_ || hooks_.busy()) {
        return;
    }
    due_ = false;
    std::vector<library::wine::PrefixUpdate> outdated = hooks_.outdated();
    std::erase_if(outdated, [this](const library::wine::PrefixUpdate& found) {
        return !tried_.emplace(found.prefix.string(), found.runner.wine.string()).second;
    });
    FromLutris lutris = hooks_.fromLutris();
    std::erase_if(lutris.prefixes, [this](const std::filesystem::path& prefix) {
        return !madeWhole_.insert(prefix).second;
    });
    if (outdated.empty() && lutris.prefixes.empty()) {
        return;
    }
    const std::vector<std::string> pads = hooks_.padEnvironment();
    for (library::wine::PrefixUpdate& found : outdated) {
        std::vector<std::string>& environment = found.session.environment;
        environment.insert(environment.end(), pads.begin(), pads.end());
    }
    running_ = true;
    worker_ = std::jthread{[this, outdated = std::move(outdated),
                            lutris = std::move(lutris)](const std::stop_token& stop) {
        keepFiles(lutris);
        for (const library::wine::PrefixUpdate& found : outdated) {
            if (!stop.stop_requested()) {
                update(found, stop);
            }
        }
        running_ = false;
    }};
}

void PrefixUpdates::keepFiles(const FromLutris& lutris) {
    for (const std::filesystem::path& prefix : lutris.prefixes) {
        std::string failure;
        if (const std::size_t kept = library::lutris::replaceLinks(prefix, lutris.data, failure);
            kept != 0) {
            lucent::info("wine", "{} keeps {} of Lutris's files itself", prefix.string(), kept);
        }
        if (!failure.empty()) {
            lucent::warn("wine", "a file of Lutris's stays a link: {}", failure);
        }
    }
}

void PrefixUpdates::update(const library::wine::PrefixUpdate& outdated,
                           const std::stop_token& stop) {
    lucent::info("wine", "updating {} from {} to {}", outdated.prefix.string(),
                 outdated.from.empty() ? "another Wine" : outdated.from.filename().string(),
                 outdated.runner.name);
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
