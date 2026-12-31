// friends_service — the one owner of `fumarole friends session`: the player's Steam friends as they
// stand, kept current by what Steam says, and the conversations with them. The session is one Steam
// sign-in, so it stays a while after the Friends screens closed, and as long as openSU runs while
// messages are notified (`stay`): one that is lost then comes back by itself.
#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "fumarole_session.hpp"
#include "library/fumarole_friends.hpp"
#include "observe/observable.hpp"

namespace opensu::app {

class FriendsService {
  public:
    using Clock = std::chrono::steady_clock;
    using Friend = library::fumarole::friends::Friend;
    using Message = library::fumarole::friends::Message;

    /// How long the session outlives the screens.
    static constexpr std::chrono::minutes lingers{10};
    /// How soon a lost session that stays is tried again, doubled each time up to the most.
    static constexpr std::chrono::seconds retryFirst{15};
    static constexpr std::chrono::seconds retryMost{std::chrono::minutes{15}};

    /// A message on its way, or one Steam did not take.
    struct Outgoing {
        std::uint64_t key{};
        std::string text{};
        bool failed{false};

        bool operator==(const Outgoing&) const = default;
    };
    struct Conversation {
        /// Newest first.
        std::vector<Message> messages{};
        bool loading{false};
        /// Steam has given the recent ones.
        bool answered{false};
        /// What Steam has not taken yet, in the order it was written.
        std::vector<Outgoing> outgoing{};
        /// Messages read on none of the account's devices.
        std::size_t unread{0};
        /// Why the messages did not come; empty when they did.
        std::string error{};

        bool operator==(const Conversation&) const = default;
    };
    struct State {
        /// Steam is asked for the list.
        bool asking{false};
        /// The list is here and follows Steam.
        bool live{false};
        /// Why there is none; empty when nothing went wrong.
        std::string error{};
        /// In the order the screen shows them (`FriendsService::before`).
        std::vector<Friend> friends{};
        std::map<std::string, Conversation> conversations{};

        [[nodiscard]] const Friend* find(const std::string& id) const;

        bool operator==(const State&) const = default;
    };

    /// Talks to `program`'s `friends session`; `came` hears each message a friend sends.
    FriendsService(std::string program,
                   std::function<void(const Friend& from, const std::string& text)> came);

    /// Follows the friends, shown to them as `showing`, until `leave`.
    void keep(const std::string& showing);
    /// The screens closed.
    void leave(Clock::time_point now);
    /// Whether the session stays without the screens, shown to friends as `showing`. Once a pass.
    void stay(bool stays, const std::string& showing, Clock::time_point now);
    /// Ends the session at once: the account it is of changed.
    void drop();
    /// Changes how the player is shown to friends.
    void show(const std::string& showing);
    /// Asks for the recent messages with a friend.
    void load(const std::string& id);
    void send(const std::string& id, const std::string& text);
    /// Sends one Steam did not take again, as the newest.
    void resend(const std::string& id, std::uint64_t key);
    /// The player has read the conversation: Steam and the account's other devices are told, once
    /// the messages are here.
    void read(const std::string& id);

    [[nodiscard]] const observe::Observable<State>& state() const noexcept {
        return state_;
    }
    /// Hands on what the session said, and ends it when it is no longer wanted. Main loop only.
    void service(Clock::time_point now);

    /// Whether `a` is listed before `b`: those in a game, those online, the rest, each by name.
    [[nodiscard]] static bool before(const Friend& a, const Friend& b);

  private:
    enum class Asked : std::uint8_t { List, Show, Messages, Send, Unread, Read };
    struct Question {
        Asked asked{};
        /// The friend it is about; empty for none.
        std::string friendId{};
        /// The message it sends (`Outgoing::key`).
        std::uint64_t key{};
    };

    void ask(Question question, const std::vector<std::string>& words);
    void hear(const std::string& line);
    void failed(const std::string& why);
    void take(const Friend& who);
    void add(const Message& message);
    /// Takes `key` off what is on its way to a friend.
    void settle(const std::string& id, std::uint64_t key);
    void edit(const std::function<void(State&)>& change);
    void ended(int status, Clock::time_point now);
    void start(const std::string& showing);

    std::string program_;
    std::function<void(const Friend&, const std::string&)> came_;
    std::unique_ptr<FumaroleSession> session_;
    /// Sessions asked to end, kept until they have.
    std::vector<std::unique_ptr<FumaroleSession>> leaving_;
    /// What the session has yet to answer, in order.
    std::deque<Question> waiting_;
    observe::Observable<State> state_;
    /// The screens are open.
    bool kept_{false};
    bool stays_{false};
    /// The sign-in ran out, or this fumarole knows no friends: no use trying again.
    bool refused_{false};
    std::optional<Clock::time_point> endsAt_;
    std::optional<Clock::time_point> retryAt_;
    std::chrono::seconds retryIn_{retryFirst};
    std::uint64_t lastKey_{0};
};

} // namespace opensu::app
