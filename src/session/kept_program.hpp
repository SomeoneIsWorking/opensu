// kept_program — a program openSU keeps running beside it in a group of its own: started, looked
// after each second, and started again when it ends, on the restart budget.
#pragma once

#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "launch/process_launcher.hpp"
#include "restart_budget.hpp"

namespace opensu::session {

class KeptProgram {
  public:
    using Clock = std::chrono::steady_clock;

    struct Options {
        /// What the log calls it.
        std::string name;
        std::filesystem::path program;
        std::vector<std::string> arguments;
        std::vector<std::string> environment;
        /// The group it runs in.
        std::string group;
        launch::Containment containment{};
        std::filesystem::path output;
    };

    explicit KeptProgram(Options options);

    /// Starts it, and starts it again once it has ended; each turn of the loop.
    void service(Clock::time_point now);
    /// Whether it ran when last looked after.
    [[nodiscard]] bool running() const noexcept {
        return looked_ && !over_;
    }

  private:
    [[nodiscard]] bool start();

    Options options_;
    launch::ProcessLauncher process_;
    RestartBudget budget_{RestartLimit{}};
    std::optional<Clock::time_point> looked_;
    bool over_{false};
};

} // namespace opensu::session
