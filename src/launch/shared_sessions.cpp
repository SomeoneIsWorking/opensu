#include "shared_sessions.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <system_error>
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

std::int64_t milliseconds(std::chrono::steady_clock::duration span) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(span).count();
}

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

SharedSessions::Held SharedSessions::usable(const std::string& key) {
    return std::ranges::find_if(sessions_, [&key](const Session& session) {
        return session.shared.key == key &&
               (session.state == State::Starting || session.state == State::Up);
    });
}

bool SharedSessions::leaving(const std::string& key) const {
    return std::ranges::any_of(sessions_, [&key](const Session& session) {
        return session.shared.key == key && session.state == State::Ending;
    });
}

void SharedSessions::drop(Held held) {
    if (--held->games == 0) {
        sessions_.erase(held);
    }
}

bool SharedSessions::join(const library::SharedSession& shared, std::string& failure,
                          const std::stop_token& stop) {
    std::unique_lock lock{mutex_};
    // Its stop would end the processes of one started beside it.
    if (!changed_.wait(lock, stop, [&] {
            return !leaving(shared.key);
        })) {
        failure = "stopped";
        return false;
    }
    if (const Held held = usable(shared.key); held != sessions_.end()) {
        ++held->games;
        const bool answered = changed_.wait(lock, stop, [&held] {
            return held->state != State::Starting;
        });
        if (!answered || held->state == State::Failed) {
            failure = answered ? held->failure : "stopped";
            drop(held);
            return false;
        }
        lucent::info("launch", "{} is shared by {} games", shared.key, held->games);
        return true;
    }
    const Held made = sessions_.emplace(sessions_.end(), containment_, shared);
    const std::string name = session_ + "-shared-" + std::to_string(made_++);
    lock.unlock();
    const bool up = start(*made, name, failure, stop);
    lock.lock();
    made->state = up ? State::Up : State::Failed;
    if (!up) {
        made->failure = failure;
        drop(made);
    }
    changed_.notify_all();
    return up;
}

bool SharedSessions::start(Session& session, const std::string& name, std::string& failure,
                           const std::stop_token& stop) const {
    const library::SharedSession& shared = session.shared;
    std::filesystem::path output;
    if (!ProcessLauncher::keepsOutput()) {
        std::error_code error;
        std::filesystem::create_directories(outputDir_, error);
        output = outputDir_ / (name + ".log");
    }
    std::vector<std::string> environment = displayEnvironment_;
    environment.insert(environment.end(), shared.environment.begin(), shared.environment.end());
    const std::vector<std::string> args{shared.start.begin() + 1, shared.start.end()};
    const auto began = std::chrono::steady_clock::now();
    if (!session.group.start(name + ".scope", shared.start.front(), args, failure, environment, {},
                             output)) {
        return false;
    }
    const auto grouped = std::chrono::steady_clock::now();
    while (session.group.startedRunning() && !stop.stop_requested() &&
           std::chrono::steady_clock::now() < grouped + startTimeout) {
        std::this_thread::sleep_for(startPoll);
    }
    const int status = session.group.startedRunning() ? -1 : session.group.exitStatus();
    const auto ready = std::chrono::steady_clock::now();
    if (status != 0) {
        failure =
            "could not start what the games of " + shared.key + " share (" +
            (status < 0 ? std::string{"it did not finish"} : "status " + std::to_string(status)) +
            ")";
        lucent::warn("launch", "{} after {} ms", failure, milliseconds(ready - began));
        end(session);
        return false;
    }
    lucent::info("launch", "{} is up in {}.scope after {} ms: its group {} ms, its start {} ms",
                 shared.key, name, milliseconds(ready - began), milliseconds(grouped - began),
                 milliseconds(ready - grouped));
    return true;
}

void SharedSessions::leave(const library::SharedSession& shared) {
    std::unique_lock lock{mutex_};
    const Held held = usable(shared.key);
    if (held == sessions_.end()) {
        return;
    }
    if (--held->games > 0) {
        lucent::info("launch", "{} stays up for {} more games", shared.key, held->games);
        return;
    }
    held->state = State::Ending;
    lock.unlock();
    end(*held);
    lock.lock();
    sessions_.erase(held);
    changed_.notify_all();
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
