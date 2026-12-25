// conversation — a child spoken with line by line over its stdin and stdout, as polkit's agent
// helper is: started in a process group of its own, its lines read as they come without blocking.
// Dropping it closes its stdin and stdout, as polkit's own agents end their helper; a child still
// running 200 ms later has its group sent SIGTERM, then SIGKILL, each result logged, and one no
// signal reaches is left to end on its closed pipes. `posix_child.cpp`; on Windows nothing is
// spoken with yet and `start` gives none (`conversation_none.cpp`).
#pragma once

#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::launch {

class Conversation {
  public:
    /// `program` started with `args`, its stderr added to the file `errors`, or dropped without
    /// one; null when it could not be.
    [[nodiscard]] static std::unique_ptr<Conversation>
    start(const std::string& program, const std::vector<std::string>& args,
          const std::filesystem::path& errors = {});

    /// The child's two pipe ends this side holds.
    struct Ends {
        int input;
        int output;
    };

    Conversation(int pid, Ends ends) noexcept;
    ~Conversation();
    Conversation(const Conversation&) = delete;
    Conversation& operator=(const Conversation&) = delete;
    Conversation(Conversation&&) = delete;
    Conversation& operator=(Conversation&&) = delete;

    /// The descriptor that turns readable when the child writes or ends, for `poll`.
    [[nodiscard]] int readable() const noexcept {
        return output_;
    }
    /// Writes `line` and a newline; false once the child no longer reads.
    bool say(std::string_view line);
    /// The whole lines the child has written since the last call, reading only what is there and
    /// no more than a piece of it at once. A line past all measure ends the conversation.
    [[nodiscard]] std::vector<std::string> heard();
    /// Waits up to `most` for the child to write or end.
    void wait(std::chrono::milliseconds most) const;
    /// Whether the child has closed its output.
    [[nodiscard]] bool ended() const noexcept {
        return ended_;
    }
    /// Closes the child's stdin and waits up to `most` for it to exit; its status, nothing when it
    /// still runs.
    [[nodiscard]] std::optional<int> finish(std::chrono::milliseconds most);

  private:
    void closeInput();

    int pid_;
    int input_;
    int output_;
    bool ended_{false};
    /// It exited and was reaped.
    std::optional<int> status_;
    std::string pending_;
};

} // namespace opensu::launch
