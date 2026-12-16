// task_board — what openSU runs, in plain terms: its session's scopes (`launch::sessionScopes`)
// as tasks in a section (a game, an app such as the browser, a service such as the stage or
// Steam), and every process on the machine for the advanced view, each with its CPU share of the
// machine and memory between two looks. Pure: the looks come from `TaskSampler`.
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "launch/process_id.hpp"
#include "launch/session_scopes.hpp"

namespace opensu::app {

enum class TaskSection : std::uint8_t { Games, Apps, Services, Processes };

/// What a scope is to the player.
enum class ScopeKind : std::uint8_t {
    /// The running game's own scope, whose cost its game's entry shows.
    Game,
    Browser,
    /// openSU's own: the stage, its session's compositor, a probe; never stopped from here.
    Own,
    Steam,
    /// A scope of the session not named here; stopped through systemd.
    Other,
};

/// One scope as a task.
struct ScopeTask {
    std::string unit{};
    ScopeKind kind{ScopeKind::Other};
    TaskSection section{TaskSection::Services};
    std::string name{};
    std::optional<std::chrono::system_clock::time_point> since{};
    /// The share of the whole machine's CPU used since the last look, 0 to 100.
    double cpuPercent{0.0};
    std::uint64_t memoryBytes{0};

    bool operator==(const ScopeTask&) const = default;
};

/// One process of the machine as a look sees it.
struct ProcessLook {
    launch::ProcessId pid{0};
    std::string name{};
    std::uint32_t uid{0};
    std::uint64_t cpuTicks{0};
    std::uint64_t residentBytes{0};
};

/// One process as a task.
struct ProcessTask {
    launch::ProcessId pid{0};
    std::string name{};
    std::string user{};
    double cpuPercent{0.0};
    std::uint64_t memoryBytes{0};
    /// It runs as the player, so Stop is offered.
    bool own{false};

    bool operator==(const ProcessTask&) const = default;
};

/// How the machine's CPU is counted between two looks.
struct CpuClock {
    std::chrono::steady_clock::duration elapsed{};
    unsigned cpus{1};
};

/// What `unit` of `session` (`<session>-<what>.scope`) is: its kind, section and name.
[[nodiscard]] ScopeTask scopeKindOf(std::string_view unit, std::string_view session);

/// The scopes of `now` as tasks, their CPU share counted from `before` (a scope new since then
/// shows 0).
[[nodiscard]] std::vector<ScopeTask> scopeTasks(std::span<const launch::ScopeUse> before,
                                                std::span<const launch::ScopeUse> now,
                                                std::string_view session, CpuClock clock);

/// The processes of `now`, the busiest first, their CPU share counted from `before`; `ownUid` is
/// the player's, `ticksPerSecond` what `cpuTicks` counts, `userName` names a uid.
[[nodiscard]] std::vector<ProcessTask> processTasks(std::span<const ProcessLook> before,
                                                    std::span<const ProcessLook> now,
                                                    std::uint32_t ownUid,
                                                    std::uint64_t ticksPerSecond, CpuClock clock,
                                                    std::string (*userName)(std::uint32_t));

/// "CPU 12% · 1.2 GB" (`ui::sizeText`).
[[nodiscard]] std::string costText(double cpuPercent, std::uint64_t memoryBytes);

} // namespace opensu::app
