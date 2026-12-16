#include "task_sampler.hpp"

#include <algorithm>
#include <utility>

#include "launch/process_table.hpp"
#include "launch/procfs.hpp"

namespace opensu::app {
namespace {

std::vector<ProcessLook> lookAtProcesses() {
    std::vector<ProcessLook> looks;
    for (const launch::ProcessId pid : launch::table::pids()) {
        if (const std::optional<launch::procfs::Usage> use = launch::procfs::usage(pid)) {
            looks.push_back(ProcessLook{.pid = pid,
                                        .name = launch::procfs::name(pid),
                                        .uid = use->uid,
                                        .cpuTicks = use->cpuTicks,
                                        .residentBytes = use->residentBytes});
        }
    }
    return looks;
}

} // namespace

TaskSampler::TaskSampler(std::string session)
    : session_{std::move(session)}, worker_{[this](const std::stop_token& stop) {
          run(stop);
      }} {
}

void TaskSampler::want(bool looking, bool everyProcess) {
    {
        const std::lock_guard lock{mutex_};
        if (looking_ == looking && everyProcess_ == everyProcess) {
            return;
        }
        looking_ = looking;
        everyProcess_ = everyProcess;
        changed_ = true;
        if (!everyProcess) {
            board_.processes.clear();
        }
    }
    wake_.notify_all();
}

void TaskSampler::stopScope(std::string unit) {
    {
        const std::lock_guard lock{mutex_};
        toStop_.push_back(std::move(unit));
        changed_ = true;
    }
    wake_.notify_all();
}

TaskSampler::Board TaskSampler::board() const {
    const std::lock_guard lock{mutex_};
    return board_;
}

void TaskSampler::run(const std::stop_token& stop) {
    std::unique_lock lock{mutex_};
    while (!stop.stop_requested()) {
        if (!toStop_.empty()) {
            std::vector<std::string> units = std::exchange(toStop_, {});
            lock.unlock();
            for (const std::string& unit : units) {
                static_cast<void>(launch::stopScope(unit));
            }
            lock.lock();
            continue;
        }
        if (!looking_) {
            wake_.wait(lock, stop, [this] {
                return looking_ || !toStop_.empty();
            });
            continue;
        }
        const bool everyProcess = everyProcess_;
        changed_ = false;
        lock.unlock();
        look(everyProcess);
        lock.lock();
        wake_.wait_for(lock, stop, every, [this] {
            return changed_;
        });
    }
}

void TaskSampler::look(bool everyProcess) {
    const Clock::time_point now = Clock::now();
    const CpuClock clock{.elapsed =
                             lookedAt_ == Clock::time_point{} ? Clock::duration{} : now - lookedAt_,
                         .cpus = std::max(std::thread::hardware_concurrency(), 1U)};
    std::vector<launch::ScopeUse> scopes = launch::sessionScopes(session_);
    std::vector<ScopeTask> scopeList = scopeTasks(scopesBefore_, scopes, session_, clock);
    std::vector<ProcessTask> processList;
    std::vector<ProcessLook> processes;
    if (everyProcess) {
        processes = lookAtProcesses();
        processList =
            processTasks(processesBefore_, processes, launch::procfs::ownUid(),
                         launch::procfs::ticksPerSecond(), clock, &launch::procfs::userName);
    }
    scopesBefore_ = std::move(scopes);
    processesBefore_ = std::move(processes);
    lookedAt_ = now;
    const std::lock_guard lock{mutex_};
    board_.scopes = std::move(scopeList);
    if (everyProcess_) {
        board_.processes = std::move(processList);
    }
}

} // namespace opensu::app
