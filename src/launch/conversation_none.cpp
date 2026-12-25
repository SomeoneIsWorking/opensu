// The conversation of a system without one: none starts.
#include "conversation.hpp"

namespace opensu::launch {

std::unique_ptr<Conversation> Conversation::start(const std::string& /*program*/,
                                                  const std::vector<std::string>& /*args*/,
                                                  const std::filesystem::path& /*errors*/) {
    return nullptr;
}

Conversation::Conversation(int pid, Ends ends) noexcept
    : pid_{pid}, input_{ends.input}, output_{ends.output} {
}

Conversation::~Conversation() = default;

bool Conversation::say(std::string_view /*line*/) {
    return false;
}

std::vector<std::string> Conversation::heard() {
    ended_ = true;
    return {};
}

void Conversation::wait(std::chrono::milliseconds /*most*/) const {
}

std::optional<int> Conversation::finish(std::chrono::milliseconds /*most*/) {
    return status_;
}

} // namespace opensu::launch
