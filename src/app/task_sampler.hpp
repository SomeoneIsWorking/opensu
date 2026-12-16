// task_sampler — looks at what openSU runs off the loop, every two seconds while the Now playing
// page wants it: the session's scopes (`launch::sessionScopes`) and, for its advanced view, every
// process (`launch::table`, `launch::procfs`), turned into tasks by `task_board`; and stops a
// scope there, since systemd may take a while.
#pragma once

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "launch/session_scopes.hpp"
#include "task_board.hpp"

namespace opensu::app {

class TaskSampler {
  public:
    /// The tasks as last looked at.
    struct Board {
        std::vector<ScopeTask> scopes;
        std::vector<ProcessTask> processes;
    };

    /// Looks at the scopes of `session` (`<session>-*.scope`).
    explicit TaskSampler(std::string session);
    TaskSampler(const TaskSampler&) = delete;
    TaskSampler& operator=(const TaskSampler&) = delete;
    ~TaskSampler() = default;

    /// Looks while `looking`, every process too with `everyProcess`; stops looking otherwise.
    void want(bool looking, bool everyProcess);
    [[nodiscard]] Board board() const;
    /// Stops scope `unit` off the loop (`launch::stopScope`), then looks again.
    void stopScope(std::string unit);

  private:
    using Clock = std::chrono::steady_clock;
    static constexpr std::chrono::seconds every{2};

    void run(const std::stop_token& stop);
    /// One look at the scopes, and the processes with `everyProcess`.
    void look(bool everyProcess);

    const std::string session_;
    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    bool looking_{false};
    bool everyProcess_{false};
    /// `want` changed what to look at since the last look.
    bool changed_{false};
    /// Scopes asked to stop, for the worker.
    std::vector<std::string> toStop_;
    Board board_;
    /// The worker's last look, which the next one counts CPU from.
    std::vector<launch::ScopeUse> scopesBefore_;
    std::vector<ProcessLook> processesBefore_;
    Clock::time_point lookedAt_{};
    /// Last, so it is joined before what it uses goes.
    std::jthread worker_;
};

} // namespace opensu::app
