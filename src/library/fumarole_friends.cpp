#include "fumarole_friends.hpp"

#include <algorithm>

#include <nlohmann/json.hpp>

#include "fumarole_lines.hpp"

namespace opensu::library::fumarole::friends {
namespace {

using nlohmann::json;
using namespace lines;

State stateOf(const std::string& name) {
    if (name == "online") {
        return State::Online;
    }
    if (name == "busy") {
        return State::Busy;
    }
    return name == "away" ? State::Away : State::Offline;
}

Friend friendOf(const json& line) {
    return Friend{.id = textOf(line, "id"),
                  .name = textOf(line, "name"),
                  .avatar = textOf(line, "avatar"),
                  .state = stateOf(textOf(line, "state")),
                  .playing = flagOf(line, "playing"),
                  .app = static_cast<std::uint32_t>(countOf(line, "app_id")),
                  .game = textOf(line, "game"),
                  .doing = textOf(line, "doing"),
                  .join = textsOf(line, "join"),
                  .lastSeen = static_cast<std::int64_t>(countOf(line, "last_seen"))};
}

Message messageOf(const json& line) {
    return Message{.friendId = textOf(line, "id"),
                   .mine = flagOf(line, "mine"),
                   .time = static_cast<std::int64_t>(countOf(line, "time")),
                   .ordinal = countOf(line, "ordinal"),
                   .text = textOf(line, "text")};
}

template <typename Entry, typename Read>
std::vector<Entry> listOf(const json& line, const char* key, Read read) {
    std::vector<Entry> entries;
    if (const auto found = line.find(key); found != line.end() && found->is_array()) {
        for (const json& entry : *found) {
            if (entry.is_object()) {
                entries.push_back(read(entry));
            }
        }
    }
    return entries;
}

} // namespace

std::optional<Event> parseEvent(std::string_view text) {
    const json line = json::parse(text, nullptr, false);
    if (!line.is_object()) {
        return std::nullopt;
    }
    const std::string event = textOf(line, "event");
    if (event == "friends") {
        return Listed{listOf<Friend>(line, "friends", friendOf)};
    }
    if (event == "friend") {
        return Changed{friendOf(line)};
    }
    if (event == "gone") {
        return Gone{textOf(line, "id")};
    }
    if (event == "shown") {
        return Shown{};
    }
    if (event == "messages") {
        return Recent{textOf(line, "id"), listOf<Message>(line, "messages", messageOf)};
    }
    if (event == "sent") {
        return Sent{messageOf(line)};
    }
    if (event == "message") {
        return Arrived{messageOf(line)};
    }
    if (event == "unread") {
        return Unread{listOf<Unread::From>(line, "friends", [](const json& entry) {
            return Unread::From{textOf(entry, "id"),
                                static_cast<std::size_t>(countOf(entry, "count"))};
        })};
    }
    if (event == "read") {
        return Read{};
    }
    if (event == "seen") {
        return Seen{textOf(line, "id")};
    }
    if (event == "error") {
        return Error{textOf(line, "message")};
    }
    return std::nullopt;
}

std::string_view showingOf(std::string_view key) noexcept {
    const auto* const found = std::ranges::find(showings, key, &Showing::key);
    return found == showings.end() ? showings.front().key : found->key;
}

} // namespace opensu::library::fumarole::friends
