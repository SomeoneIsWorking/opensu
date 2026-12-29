// conversation_child — the process a `Conversation` speaks with and the pipes to it, one per
// system: `posix_child.cpp`, `win32_child.cpp`. Dropping it ends the process.
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::launch {

/// How long a dropped conversation's child has to end on its closed pipes before it is ended.
inline constexpr std::chrono::milliseconds conversationCloseGrace{200};

class ConversationChild {
  public:
    ConversationChild() = default;
    virtual ~ConversationChild() = default;
    ConversationChild(const ConversationChild&) = delete;
    ConversationChild& operator=(const ConversationChild&) = delete;
    ConversationChild(ConversationChild&&) = delete;
    ConversationChild& operator=(ConversationChild&&) = delete;

    /// As `Conversation::start`.
    [[nodiscard]] static std::unique_ptr<ConversationChild>
    start(const std::string& program, const std::vector<std::string>& args,
          const std::filesystem::path& errors);

    /// What a read came to: there may be more, nothing is there now, or nothing comes any more.
    enum class Read : std::uint8_t { Some, Nothing, Ended };

    [[nodiscard]] virtual int readable() const noexcept = 0;
    /// Writes all of `bytes` to its stdin; false once it no longer reads.
    virtual bool write(std::string_view bytes) = 0;
    /// Adds a piece of what is there to `into`, without waiting.
    virtual Read read(std::string& into) = 0;
    virtual void wait(std::chrono::milliseconds most) const = 0;
    [[nodiscard]] virtual std::optional<int> finish(std::chrono::milliseconds most) = 0;
};

} // namespace opensu::launch
