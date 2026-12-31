// friends_controller — the Friends screens' owner: opens them over the shell (the Library tile),
// says how a friend can be joined and starts the game that joins them, holds what is half written
// and keeps how the player is shown to friends. What the screens show is `FriendsService`'s state.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "artwork/web_pictures.hpp"
#include "audio/sdl_sound_player.hpp"
#include "friends_service.hpp"
#include "library/game.hpp"
#include "message_notices.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

/// What a friend's card is called, before their id.
inline constexpr std::string_view friendCardPrefix{"friend/"};

class FriendsController {
  public:
    using Friend = FriendsService::Friend;

    struct Parts {
        gpu2d::ui::Navigator& navigator;
        const ui::Chrome& chrome;
        ui::ScreenImages& images;
        audio::SdlSoundPlayer& sounds;
        FriendsService& service;
        /// The friends' pictures.
        artwork::WebPictures& pictures;
        /// How the player is shown to friends, as kept in the settings.
        std::function<std::string()> showing;
        std::function<void(const std::string& key)> keepShowing;
        /// The library's game of a Steam app; null for none.
        std::function<const library::Game*(std::uint32_t app)> game;
        /// Opens that game's page.
        std::function<void(std::uint32_t app)> openGame;
        /// Starts a game with the words that join a friend.
        std::function<void(const library::Game& game, const std::vector<std::string>& join)> join;
        /// Whether the player sees the interface: what is on its screens counts as read.
        std::function<bool()> seen;
        MessageNotices& notices;
        /// Opens Settings › Notifications.
        std::function<void()> openNotifications;
    };

    /// How the game a friend plays can be entered from here.
    enum class Way : std::uint8_t {
        /// Steam gives none.
        None,
        Join,
        /// The game is the player's and not installed.
        Install,
        /// The game is not in the library.
        NotOwned,
    };

    explicit FriendsController(Parts parts);

    void open();
    void close();
    [[nodiscard]] bool isOpen() const;
    /// The name of the friend whose page is on top; empty for none.
    [[nodiscard]] std::string openName() const;
    /// Whether that page is this friend's.
    [[nodiscard]] bool shows(const std::string& id) const;
    /// Follows the screens, and lets the session go once they closed. Main loop only.
    void service();

    // What the screens ask.
    [[nodiscard]] const FriendsService::State& state() const noexcept {
        return parts_.service.state().get();
    }
    /// Counts each change to what the screens show, pictures included.
    [[nodiscard]] std::uint64_t revision() const noexcept {
        return revision_ + parts_.pictures.arrivals();
    }
    [[nodiscard]] std::filesystem::path picture(const Friend& who) const;
    [[nodiscard]] std::filesystem::path pictureOf(const std::string& id) const;
    [[nodiscard]] std::string showing() const;
    void showAs(const std::string& key);
    /// Asks Steam again after a failure.
    void retry();
    void openFriend(const std::string& id);
    /// Opens a friend's page alone, over whatever is open.
    void answer(const std::string& id);
    void markRead(const std::string& id);
    /// Whether messages are notified, and whether this friend's are.
    [[nodiscard]] bool notifies() const;
    [[nodiscard]] bool silenced(const std::string& id) const;
    void silence(const std::string& id, bool silenced);
    void openNotifications();
    [[nodiscard]] Way wayInto(const Friend& who) const;
    /// The library's game a friend plays; null for none.
    [[nodiscard]] const library::Game* gameOf(const Friend& who) const;
    void openGame(const std::string& id);
    void join(const std::string& id);
    /// What is written to a friend and not sent.
    [[nodiscard]] const std::string& draft(const std::string& id) const;
    void edit(const std::string& id, std::string text);
    /// Sends it; false when there is nothing in it.
    bool send(const std::string& id);
    void resend(const std::string& id, std::uint64_t key);

  private:
    Parts parts_;
    observe::Subscription counted_;
    std::uint64_t revision_{0};
    /// The screens are open, or were at the last look.
    bool open_{false};
    /// The first friend takes the focus once the list is laid out.
    bool focusFirst_{false};
    /// By friend.
    std::map<std::string, std::string> drafts_;
    std::string noDraft_;
};

} // namespace opensu::app
