#include "task_board.hpp"

#include <algorithm>
#include <cmath>
#include <map>

#include "ui/size_text.hpp"

namespace opensu::app {
namespace {

constexpr double percent = 100.0;

double share(double used, double available) {
    return available > 0.0 ? std::clamp(used / available * percent, 0.0, percent) : 0.0;
}

double seconds(CpuClock clock) {
    return std::chrono::duration<double>{clock.elapsed}.count() * std::max(clock.cpus, 1U);
}

} // namespace

ScopeTask scopeKindOf(std::string_view unit, std::string_view session) {
    ScopeTask task{.unit = std::string{unit}};
    std::string_view what = unit;
    if (what.starts_with(session) && what.size() > session.size() && what[session.size()] == '-') {
        what.remove_prefix(session.size() + 1);
    }
    constexpr std::string_view scope = ".scope";
    if (what.ends_with(scope)) {
        what.remove_suffix(scope.size());
    }
    if (what.starts_with("game-")) {
        task.kind = ScopeKind::Game;
        task.section = TaskSection::Games;
    } else if (what == "browser") {
        task.kind = ScopeKind::Browser;
        task.section = TaskSection::Apps;
        task.name = "Web browser";
    } else if (what == "stage" || what.starts_with("stage-")) {
        task.kind = ScopeKind::Own;
        task.name = "Game stage";
    } else if (what == "compositor") {
        task.kind = ScopeKind::Own;
        task.name = "Session display";
    } else if (what == "probe") {
        task.kind = ScopeKind::Own;
        task.name = "Launch check";
    } else if (what == "steam") {
        task.kind = ScopeKind::Steam;
        task.name = "Steam";
    } else if (what == "steam-bus") {
        task.kind = ScopeKind::Steam;
        task.name = "Steam's keyring";
    } else {
        task.name = std::string{what};
    }
    return task;
}

std::vector<ScopeTask> scopeTasks(std::span<const launch::ScopeUse> before,
                                  std::span<const launch::ScopeUse> now, std::string_view session,
                                  CpuClock clock) {
    std::vector<ScopeTask> tasks;
    const double available = seconds(clock);
    for (const launch::ScopeUse& use : now) {
        ScopeTask task = scopeKindOf(use.unit, session);
        task.since = use.since;
        task.memoryBytes = use.memoryBytes;
        const auto earlier = std::ranges::find(before, use.unit, &launch::ScopeUse::unit);
        if (earlier != before.end() && use.cpuMicros >= earlier->cpuMicros) {
            const double used = static_cast<double>(use.cpuMicros - earlier->cpuMicros) / 1e6;
            task.cpuPercent = share(used, available);
        }
        tasks.push_back(std::move(task));
    }
    return tasks;
}

std::vector<ProcessTask> processTasks(std::span<const ProcessLook> before,
                                      std::span<const ProcessLook> now, std::uint32_t ownUid,
                                      std::uint64_t ticksPerSecond, CpuClock clock,
                                      std::string (*userName)(std::uint32_t)) {
    std::map<launch::ProcessId, std::uint64_t> earlier;
    for (const ProcessLook& look : before) {
        earlier.emplace(look.pid, look.cpuTicks);
    }
    std::map<std::uint32_t, std::string> users;
    const double available = seconds(clock);
    std::vector<ProcessTask> tasks;
    tasks.reserve(now.size());
    for (const ProcessLook& look : now) {
        auto [user, added] = users.try_emplace(look.uid);
        if (added) {
            user->second = userName(look.uid);
        }
        ProcessTask task{.pid = look.pid,
                         .name = look.name,
                         .user = user->second,
                         .cpuPercent = 0.0,
                         .memoryBytes = look.residentBytes,
                         .own = look.uid == ownUid};
        const auto found = earlier.find(look.pid);
        if (found != earlier.end() && ticksPerSecond > 0 && look.cpuTicks >= found->second) {
            const double used = static_cast<double>(look.cpuTicks - found->second) /
                                static_cast<double>(ticksPerSecond);
            task.cpuPercent = share(used, available);
        }
        tasks.push_back(std::move(task));
    }
    std::ranges::stable_sort(tasks, [](const ProcessTask& a, const ProcessTask& b) {
        return a.cpuPercent != b.cpuPercent ? a.cpuPercent > b.cpuPercent
                                            : a.memoryBytes > b.memoryBytes;
    });
    return tasks;
}

std::string costText(double cpuPercent, std::uint64_t memoryBytes) {
    return "CPU " + std::to_string(static_cast<long long>(std::round(cpuPercent))) + "% \xC2\xB7 " +
           ui::sizeText(memoryBytes);
}

} // namespace opensu::app
