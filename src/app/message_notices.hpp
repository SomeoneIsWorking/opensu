// message_notices — what the player is told of a friend's new message: the card over the game or
// the interface, and the one the Guide menu leads with while it is not read. Nothing of it shows
// in a picture somebody else watches. The settings say how much is told, and a friend can be
// silenced alone.
#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "friends_service.hpp"
#include "preferences.hpp"
#include "ui/notice.hpp"

namespace opensu::app {

class MessageNotices {
  public:
    using Friend = FriendsService::Friend;

    struct Hooks {
        std::function<void(ui::Notice notice)> show;
        /// Takes away what is shown about `subject`.
        std::function<void(const std::string& subject)> drop;
        /// The friend's conversation is in front of the player.
        std::function<bool(const std::string& id)> reads;
        /// Somebody else sees the screen: a guest's stream of the game here.
        std::function<bool()> watched;
        /// A picture on the web as a file, and whether it is on its way.
        std::function<std::filesystem::path(const std::string& url)> picture;
        std::function<bool(const std::string& url)> loading;
    };
    /// A message that is not read.
    struct Newest {
        std::string friendId{};
        std::string name{};
        /// Empty when only the name is told.
        std::string text{};

        bool operator==(const Newest&) const = default;
    };

    MessageNotices(Preferences& preferences, FriendsService& service, Hooks hooks)
        : preferences_{preferences}, service_{service}, hooks_{std::move(hooks)} {
    }

    /// Whether messages are notified at all.
    [[nodiscard]] bool on() const;
    /// `from` sent `text`.
    void came(const Friend& from, const std::string& text);
    /// Shows what waited for its picture, and forgets what was read. Main loop only.
    void service();
    /// The latest one that waits to be read.
    [[nodiscard]] std::optional<Newest> newest() const;

    [[nodiscard]] bool silenced(const std::string& id) const;
    /// Silences a friend, or lets them be heard again.
    void silence(const std::string& id, bool silenced);

  private:
    struct Came {
        std::string id;
        std::string name;
        std::string avatar;
        std::string text;
        /// The card is still to be shown, once the picture is here.
        bool waits{false};
    };

    [[nodiscard]] bool tellsText() const;

    Preferences& preferences_;
    FriendsService& service_;
    Hooks hooks_;
    /// The last of each friend that is not read, the latest at the end.
    std::vector<Came> unread_;
};

} // namespace opensu::app
