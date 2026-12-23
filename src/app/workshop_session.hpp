// workshop_session — one running `fumarole workshop session`, spoken with off the loop: the lines
// said to it, the lines it answers, and how it ended. Asked to leave, it closes the session's input
// and gives it a moment to sign off by itself.
#pragma once

#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

namespace opensu::app {

class WorkshopSession {
  public:
    /// Starts `program` with `args`.
    WorkshopSession(std::string program, std::vector<std::string> args);
    ~WorkshopSession();
    WorkshopSession(const WorkshopSession&) = delete;
    WorkshopSession& operator=(const WorkshopSession&) = delete;
    WorkshopSession(WorkshopSession&&) = delete;
    WorkshopSession& operator=(WorkshopSession&&) = delete;

    void say(std::string line);
    /// The lines it wrote since the last call.
    [[nodiscard]] std::vector<std::string> heard();
    /// Asks it to end; `ended` says when it has.
    void leave();
    /// Its exit status once it ended; -1 for one that did not start or had to be stopped.
    [[nodiscard]] std::optional<int> ended() const;

  private:
    void run(const std::stop_token& stop, const std::string& program,
             const std::vector<std::string>& args);

    mutable std::mutex mutex_;
    std::vector<std::string> said_;
    std::vector<std::string> heard_;
    std::optional<int> status_;
    /// Last, so it is stopped and joined before the rest goes.
    std::jthread worker_;
};

} // namespace opensu::app
