#include "shared_sessions.hpp"

#include <algorithm>
#include <chrono>
#include <optional>
#include <string>
#include <thread>
#include <utility>

#include "child_process.hpp"
#include "lucent/log.h"

namespace opensu::launch {
namespace {

/// How long a session's start may take: a new prefix is created on the first.
constexpr auto startTimeout = std::chrono::minutes{3};
/// How often the start is looked at while it runs.
constexpr auto startPoll = std::chrono::milliseconds{100};
/// How long a session's stop (`wineserver -k`) may take.
constexpr auto stopTimeout = std::chrono::seconds{10};

} // namespace

SharedSessions::SharedSessions(std::string session, Containment containment,
                               std::filesystem::path outputDir,
                               std::vector<std::string> displayEnvironment)
    : session_{std::move(session)}, containment_{containment}, outputDir_{std::move(outputDir)},
      displayEnvironment_{std::move(displayEnvironment)} {
}

SharedSessions::~SharedSessions() {
    const std::lock_guard lock{mutex_};
    for (Session& session : sessions_) {
        end(session);
    }
}

bool SharedSessions::join(const library::SharedSession& shared,
                          const std::vector<std::string>& gameEnvironment, std::string& failure) {
    const std::lock_guard lock{mutex_};
    const auto held = std::ranges::find(sessions_, shared.key, [](const Session& session) {
        return session.shared.key;
    });
    if (held != sessions_.end()) {
        ++held->games;
        lucent::info("launch", "{} is shared by {} games", shared.key, held->games);
        return true;
    }
    Session& session = sessions_.emplace_back(containment_);
    session.shared = shared;
    const std::string name = session_ + "-shared-" + std::to_string(made_++);
    std::filesystem::path output;
    if (!ProcessLauncher::keepsOutput()) {
        std::error_code error;
        std::filesystem::create_directories(outputDir_, error);
        output = outputDir_ / (name + ".log");
    }
    std::vector<std::string> environment = displayEnvironment_;
    environment.insert(environment.end(), gameEnvironment.begin(), gameEnvironment.end());
    environment.insert(environment.end(), shared.environment.begin(), shared.environment.end());
    const std::vector<std::string> args{shared.start.begin() + 1, shared.start.end()};
    if (!session.group.start(name + ".scope", shared.start.front(), args, failure, environment, {},
                             output)) {
        sessions_.pop_back();
        return false;
    }
    const auto deadline = std::chrono::steady_clock::now() + startTimeout;
    while (session.group.startedRunning() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(startPoll);
    }
    const int status = session.group.startedRunning() ? -1 : session.group.exitStatus();
    if (status != 0) {
        failure =
            "could not start what the games of " + shared.key + " share (" +
            (status < 0 ? std::string{"it did not finish"} : "status " + std::to_string(status)) +
            ")";
        end(session);
        sessions_.pop_back();
        return false;
    }
    session.games = 1;
    lucent::info("launch", "{} is up in {}.scope", shared.key, name);
    return true;
}

void SharedSessions::leave(const library::SharedSession& shared) {
    const std::lock_guard lock{mutex_};
    const auto held = std::ranges::find(sessions_, shared.key, [](const Session& session) {
        return session.shared.key;
    });
    if (held == sessions_.end()) {
        return;
    }
    if (--held->games > 0) {
        lucent::info("launch", "{} stays up for {} more games", shared.key, held->games);
        return;
    }
    end(*held);
    sessions_.erase(held);
}

void SharedSessions::end(Session& session) {
    const library::SharedSession& shared = session.shared;
    if (!shared.stop.empty()) {
        std::vector<std::string> args = shared.environment;
        args.insert(args.end(), shared.stop.begin(), shared.stop.end());
        const std::optional<int> ended = child::run("/usr/bin/env", args, stopTimeout);
        lucent::info("launch", "{} is over: {} ended {}", shared.key, shared.stop.front(),
                     ended ? std::to_string(*ended) : "by its timeout");
    }
    session.group.stop();
}

} // namespace opensu::launch
