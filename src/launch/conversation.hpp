// conversation — a child spoken with line by line over its stdin and stdout, as polkit's agent
// helper and a program plugin are: started with a process group (a Job Object on Windows) of its
// own, its lines read as they come without blocking. Dropping it closes its stdin and stdout, as
// polkit's own agents end their helper; a child still running 200 ms later is ended with all it
// started. Lines are cut here, and `ConversationChild` is the system's process and pipes.
#pragma once

#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::launch {

class ConversationChild;

class Conversation {
  public:
    /// `program` started with `args`, its stderr added to the file `errors`, or dropped without
    /// one; null when it could not be.
    [[nodiscard]] static std::unique_ptr<Conversation>
    start(const std::string& program, const std::vector<std::string>& args,
          const std::filesystem::path& errors = {});

    explicit Conversation(std::unique_ptr<ConversationChild> child) noexcept;
    ~Conversation();
    Conversation(const Conversation&) = delete;
    Conversation& operator=(const Conversation&) = delete;
    Conversation(Conversation&&) = delete;
    Conversation& operator=(Conversation&&) = delete;

    /// The descriptor that turns readable when the child writes or ends, for `poll`; -1 on Windows.
    [[nodiscard]] int readable() const noexcept;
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
    std::unique_ptr<ConversationChild> child_;
    bool ended_{false};
    std::string pending_;
};

} // namespace opensu::launch
