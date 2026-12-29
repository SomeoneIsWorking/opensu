#include "conversation.hpp"

#include <cstddef>
#include <utility>

#include "conversation_child.hpp"
#include "lucent/log.h"

namespace opensu::launch {
namespace {

/// How much is taken in at once, so a child that never stops writing holds nothing up.
constexpr std::size_t heardAtOnce = std::size_t{1} << 20U;
/// A line longer than this is no answer.
constexpr std::size_t longestLine = std::size_t{32} << 20U;

} // namespace

std::unique_ptr<Conversation> Conversation::start(const std::string& program,
                                                  const std::vector<std::string>& args,
                                                  const std::filesystem::path& errors) {
    std::unique_ptr<ConversationChild> child = ConversationChild::start(program, args, errors);
    return child == nullptr ? nullptr : std::make_unique<Conversation>(std::move(child));
}

Conversation::Conversation(std::unique_ptr<ConversationChild> child) noexcept
    : child_{std::move(child)} {
}

Conversation::~Conversation() = default;

int Conversation::readable() const noexcept {
    return child_->readable();
}

bool Conversation::say(std::string_view line) {
    return child_->write(line) && child_->write("\n");
}

std::vector<std::string> Conversation::heard() {
    using Read = ConversationChild::Read;
    const std::size_t before = pending_.size();
    Read read = Read::Some;
    while (read == Read::Some && pending_.size() - before < heardAtOnce) {
        read = child_->read(pending_);
    }
    ended_ = read == Read::Ended;
    std::vector<std::string> lines;
    std::size_t start = 0;
    for (std::size_t end = pending_.find('\n'); end != std::string::npos;
         end = pending_.find('\n', start)) {
        // A Windows program's text output ends its lines with a carriage return as well.
        const std::size_t past = end > start && pending_[end - 1] == '\r' ? end - 1 : end;
        lines.push_back(pending_.substr(start, past - start));
        start = end + 1;
    }
    pending_.erase(0, start);
    if (pending_.size() > longestLine) {
        lucent::warn("launch", "a program wrote a line with no end; leaving it");
        pending_.clear();
        ended_ = true;
    }
    if (ended_ && !pending_.empty()) {
        lines.push_back(std::exchange(pending_, std::string{}));
    }
    return lines;
}

void Conversation::wait(std::chrono::milliseconds most) const {
    child_->wait(most);
}

std::optional<int> Conversation::finish(std::chrono::milliseconds most) {
    return child_->finish(most);
}

} // namespace opensu::launch
