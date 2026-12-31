// guide_menu_controller — what the Guide menu holds and does: one menu over the home screen or a
// running game, with places and actions only (the running game's actions, Keyboard among them
// where it can type into the game, then the places the games are in, the consoles and the stores
// each on a page of theirs, and Search (over a game they cover it while it keeps running, and
// Resume brings it back); Now playing, Devices, Downloads, Settings and Power). What is changed in
// place is Quick settings'. A game's state commands go through `RetroSession`, power through
// `host::Power` and the session switch through `host::SessionMode`. Every step that throws
// something away (Close game, Load state, Reset game, Restart, Shut down, the session switch) asks
// first, one rule. Save and close keeps the game where it is for its next start, and the menu says
// when a game resumed. Over a game here, Invite to play and Players hold who may join and who has,
// with Kick. A game here with more than one window gets Windows, whose rows put one in front. Now
// playing, Devices, Downloads and Settings open over the menu, so Back from them
// returns to it as it was left.
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "host/power.hpp"
#include "host/screens.hpp"
#include "host/session_mode.hpp"
#include "lan/peer_book.hpp"
#include "library/sections.hpp"
#include "message_notices.hpp"
#include "port/port_link.hpp"
#include "retro_session.hpp"
#include "stage_front.hpp"
#include "ui/home_places.hpp"
#include "ui/row_widgets.hpp"
#include "ui/screen_images.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

/// What the menu is opened over.
struct GuideContext {
    /// A game is running; its title heads the menu.
    bool inGame{false};
    /// Back leaves openSU, as a TV remote's does.
    bool backLeaves{false};
    /// The game runs on another openSU and streams here: Close game ends remote play.
    bool remote{false};
    /// That game was running there before this one joined, and goes on when it leaves.
    bool joined{false};
    std::string title{};
    /// Where the games are, and the id of the place shown.
    std::vector<ui::HomePlace> places{};
    std::string place{};
    /// The running game runs here, so its Game settings open beside it.
    bool gameSettings{false};
    /// The on-screen keyboard can type into the game: Keyboard.
    bool typesIntoGame{false};
    /// openSU can turn the screen off: Power leads with Screen off.
    bool turnsScreenOff{false};
    /// openSU is the login session: Power ends with Switch to desktop.
    bool loginSession{false};
    /// Session mode is installed: Power offers Switch to session mode, else Install session
    /// mode. Outside the login session only.
    bool sessionInstalled{false};
    /// The game here can write down where it is and close, to go on from there: Suspend game.
    bool suspends{false};
    /// The game here can take a guest: Invite to play, listing `invitable`.
    bool takesGuests{false};
    std::vector<lan::Peer> invitable{};
    /// Who plays the game here: Players.
    std::vector<lan::Peer> guests{};
    /// The friend's message that waits to be read, which the menu leads with, and their picture.
    std::optional<MessageNotices::Newest> message{};
    std::filesystem::path messagePicture{};
    /// The game was started for the one guest there is, and closes as it goes.
    bool closesWithGuest{false};
    /// The guest in the player's seat of the game here: Players leads with Continue here.
    std::optional<lan::Peer> seatThere{};
    /// The windows of the game here to switch between: Windows.
    std::vector<StageWindow> windows{};
    /// The screen openSU can move to and is not on: Show on it.
    std::optional<host::Screen> otherScreen{};
};

class GuideMenuController final : public ui::RowActions {
  public:
    /// A page a place opens over the menu.
    struct Page {
        std::function<bool()> isOpen;
        std::function<void()> open;
        std::function<void()> close;
    };

    /// What an entry asks of the shell app.
    struct Hooks {
        /// What the menu opens over: a running game, or the home screen.
        std::function<GuideContext()> context;
        /// Goes to a place's tab or folder; over a running game, which keeps running behind it.
        std::function<void(const ui::HomeStyle::Press&)> goTo;
        /// Brings the running game back into view and gives it the input.
        std::function<void()> resume;
        Page nowPlaying;
        Page downloads;
        Page settings;
        /// How the running port's online game stands (`PortOnline`).
        Page online;
        /// The running game's mods (`ModsController`), and whether it takes any.
        Page mods;
        std::function<bool()> takesMods;
        /// The conversation with a friend (`FriendsController`), and what marks it as read.
        Page conversation;
        std::function<void(const std::string& friendId)> markRead;
        /// Opens the search panel.
        std::function<void()> openSearch;
        /// Ends the running game, or remote play.
        std::function<void()> closeGame;
        /// Has the running game suspend itself.
        std::function<void()> suspendGame;
        /// Opens the running game's Game settings beside it, once the menu has closed.
        std::function<void()> openGameSettings;
        /// Opens the on-screen keyboard over the running game, typing into it.
        std::function<void()> openKeyboard;
        /// Keeps a Rotate screen press as the running game's own setting.
        std::function<void()> keepScreenTurn;
        /// Turns the screen off with the menu left open, so the touch that brings it back reaches
        /// no game.
        std::function<void()> screenOff;
        /// Opens the Install session mode dialog.
        std::function<void()> installSession;
        /// Minimises openSU's window, so the desktop behind it shows; a running game keeps running.
        std::function<void()> minimise;
        /// Closes openSU as the OS's close does: a running game ends first.
        std::function<void()> quit;
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// Invites `peer` to the game here (`RemotePlay::invite`).
        std::function<void(const lan::Peer& peer)> invite;
        /// Removes the guest `peerId` from the game here (`RemotePlay::kick`).
        std::function<void(const std::string& peerId)> kick;
        /// The player here takes its seat back from the guest in it (`RemotePlay::continueHere`).
        std::function<void()> continueHere;
        /// Puts a window of the game here in front (`StageFront::pick`); false when it closed.
        std::function<bool(std::uint64_t window)> pickWindow;
        /// What of its quick saves the running game can do now; nothing for one that is no fan port
        /// with the SDK (`PortSession`). And asks it for one.
        std::function<std::optional<port::Saves>()> portSaves;
        std::function<void(port::PortLink::Act act)> portAct;
        /// How the running port's online game stands, in a word or two; nothing for any other game.
        std::function<std::optional<std::string>()> portOnline;
        /// Moves openSU and its game to screen `id` (`host::Screens::use`).
        std::function<void(const std::string& id)> showOn;
    };

    struct Services {
        /// Null where the machine has no power service; Sleep, Restart and Shut down are left out.
        host::Power* power;
        /// Null where there is no session mode; its rows are left out.
        host::SessionMode* session;
        RetroSession& retro;
        /// Where the rows' icons come from.
        ui::ScreenImages& images;
    };

    GuideMenuController(gpu2d::ui::Navigator& navigator, Services services,
                        audio::SdlSoundPlayer& sounds, Hooks hooks)
        : navigator_{navigator}, power_{services.power}, session_{services.session},
          retro_{services.retro}, images_{services.images}, sounds_{sounds},
          hooks_{std::move(hooks)} {
    }

    /// Where the rows' icons come from.
    [[nodiscard]] ui::ScreenImages& images() noexcept {
        return images_;
    }

    /// Opens the menu over what the hooks say it is over, or closes it when open.
    void toggle();
    /// Opens the page of the places under `group`: over the open menu, else by itself, and Back
    /// then leads to where it was opened from.
    void openGroup(const std::string& group);
    /// Closes the menu and what it opened over itself, with iiSU's Close sound.
    void close();
    [[nodiscard]] bool isOpen() const;
    /// Open with no page over it, so it has the buttons.
    [[nodiscard]] bool inFront() const;
    /// The menu itself is on top, no list of its own over it, so Back leaves it.
    [[nodiscard]] bool atMenu() const;
    /// Once a loop pass: a page over the menu having gone, its rows show what is true now. A game
    /// ending needs none of this: the shell closes the menu then (`closePages`).
    void service();

    // What the screens ask.
    /// The menu's heading: the game's title, or openSU's name.
    [[nodiscard]] std::string title() const;
    /// What Back does here, for its prompt.
    [[nodiscard]] std::string_view backLabel() const noexcept {
        return context_.inGame ? "Resume" : context_.backLeaves ? "Leave" : "Close";
    }
    [[nodiscard]] bool inGame() const noexcept {
        return context_.inGame;
    }
    /// The waiting message, the running game's actions and the places, under their headings.
    [[nodiscard]] std::vector<ui::SettingsRow> places() const;
    /// The places under `group`.
    [[nodiscard]] std::vector<ui::SettingsRow> placesUnder(std::string_view group) const;
    /// The row the menu opens on: Answer while a message waits, the place shown, or the game's
    /// first.
    [[nodiscard]] std::string firstFocus() const;
    /// The highlight goes from an answered message to where the menu would open without one.
    void leaveMessage();
    /// Sleep, Restart, Shut down and the way out of openSU.
    [[nodiscard]] std::vector<ui::SettingsRow> power() const;
    /// The paired openSUs on the LAN that are not in the game here.
    [[nodiscard]] std::vector<ui::SettingsRow> invitable() const;
    /// The game's guests, each with Kick.
    [[nodiscard]] std::vector<ui::SettingsRow> players() const;
    /// The game's windows by title, the one in front marked.
    [[nodiscard]] std::vector<ui::SettingsRow> windows() const;
    void run(const std::string& id, int step) override;
    void openPage(const std::string& id) override;

  private:
    /// The menu on the stack, or the page opened without it; null for neither.
    [[nodiscard]] const gpu2d::ui::Screen* menu() const;
    /// What opening makes ready, `context_` being read.
    void opening();
    /// Reads what the rows show that is slow to read: the game's state.
    void read();
    /// Closes the page `id` opened over the menu.
    void closePage(std::string_view id);
    /// Closes the menu, then does `then`.
    void leave(const std::function<void()>& then);
    /// Opens `page` over the menu; a page already open under it is shown by closing the menu.
    void show(const Page& page);
    /// The place shown, or the group it is under.
    [[nodiscard]] const ui::HomePlace* placeShown() const;
    void runGame(const std::string& id);
    /// A running port's Save state, Load state and Undo load.
    [[nodiscard]] std::vector<ui::SettingsRow> portSaveRows() const;
    void runPower(const std::string& id);
    void runTogether(const std::string& id);
    void runWindow(const std::string& id);
    /// Tells the player why a change was refused; `what` names it, when it is not plain.
    void refuse(const std::string& reason, const std::string& what = {});

    gpu2d::ui::Navigator& navigator_;
    host::Power* power_;
    host::SessionMode* session_;
    RetroSession& retro_;
    ui::ScreenImages& images_;
    audio::SdlSoundPlayer& sounds_;
    Hooks hooks_;
    GuideContext context_;
    /// Closes the page opened over the menu, which the menu's close takes with it.
    std::function<void()> closeShown_;
    /// A page covered the menu at the last `service`.
    bool covered_{false};
    /// The local game was last told to wait for the menu.
    bool holding_{false};
    /// The running game's opensu-retro state, read as the menu opens and after each command.
    std::optional<RetroSession::Status> retroStatus_;
};

} // namespace opensu::app
