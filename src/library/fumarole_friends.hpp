// fumarole_friends — what `fumarole friends session` is asked and answers: the player's Steam
// friends as they stand and change, how to join the game one plays, and the messages with them, one
// JSON object a line. The contract is fumarole's docs/friends.md. Pure.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace opensu::library::fumarole::friends {

enum class State : std::uint8_t { Offline, Online, Busy, Away };

struct Friend {
    /// The Steam id.
    std::string id;
    std::string name;
    /// The picture's web address; empty for none.
    std::string avatar;
    State state{State::Offline};
    /// In a game, whether Steam sells it (`app`, `game`) or not.
    bool playing{false};
    std::uint32_t app{0};
    std::string game;
    /// What the game says they do in it.
    std::string doing;
    /// The words the game takes to join them; empty when Steam gives no way in.
    std::vector<std::string> join;
    /// Seconds since the epoch; 0 when Steam does not say.
    std::int64_t lastSeen{0};

    bool operator==(const Friend&) const = default;
};

struct Message {
    /// Whose conversation it is in.
    std::string friendId;
    /// Written by the player.
    bool mine{false};
    std::int64_t time{0};
    /// The order of messages within a second.
    std::uint64_t ordinal{0};
    std::string text;

    bool operator==(const Message&) const = default;
};

/// All of them, the answer to `list`.
struct Listed {
    std::vector<Friend> friends;
};
/// One as they stand now.
struct Changed {
    Friend who;
};
/// No longer a friend.
struct Gone {
    std::string id;
};
/// The player is shown to friends as asked.
struct Shown {};
/// The recent messages with a friend, oldest first.
struct Recent {
    std::string id;
    std::vector<Message> messages;
};
/// Steam took a message.
struct Sent {
    Message message;
};
/// A message came, or the player sent one on another device.
struct Arrived {
    Message message;
};
/// The friends with messages the account read on no device.
struct Unread {
    struct From {
        std::string id;
        std::size_t count{0};

        bool operator==(const From&) const = default;
    };
    std::vector<From> friends;
};
/// Steam and the account's other devices know what was read here.
struct Read {};
/// A friend's messages were read on another device.
struct Seen {
    std::string id;
};
/// A command failed.
struct Error {
    std::string message;
};

using Event =
    std::variant<Listed, Changed, Gone, Shown, Recent, Sent, Arrived, Unread, Read, Seen, Error>;

/// What one line of the session says; nothing for a line that is none of its events.
[[nodiscard]] std::optional<Event> parseEvent(std::string_view line);

/// How the player is shown to friends while the session runs.
struct Showing {
    /// What `--as` and `show` take, and what the player reads.
    std::string_view key;
    std::string_view label;
};
/// The first is the one before the player chooses: nobody is told anything.
inline constexpr std::array showings{Showing{"invisible", "Invisible"}, Showing{"online", "Online"},
                                     Showing{"away", "Away"}};

/// `key` when it is one of `showings`, else the first's.
[[nodiscard]] std::string_view showingOf(std::string_view key) noexcept;

} // namespace opensu::library::fumarole::friends
