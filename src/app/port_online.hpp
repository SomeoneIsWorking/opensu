// port_online — a fan port's own online game (sdk/port) from openSU: Play online on its page asks
// whether to host or to join with a friend's code and starts the port into it, and the Guide's Play
// online shows how it stands on `OnlineScreen`, with the code for the friend, the friend's reply
// and Leave. The port owns the connection; its codes are passed on as they are and never logged.
#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "keyboard_pad.hpp"
#include "lan/peer_book.hpp"
#include "library/game.hpp"
#include "online_card.hpp"
#include "port/messages.hpp"
#include "port_session.hpp"

namespace opensu::app {

class PortOnline final : public OnlineCard {
  public:
    struct Hooks {
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// Puts `text` on the system clipboard.
        std::function<void(const std::string& text)> copy;
        /// Starts `game` into the online game `go`.
        std::function<void(const library::Game& game, const port::Go& go)> start;
        /// The paired openSUs on the LAN now.
        std::function<std::vector<lan::Peer>()> peers;
        /// Invites `peer` to `game`'s online game, which it joins with `code`.
        std::function<void(const lan::Peer& peer, const library::Game& game,
                           const std::string& code)>
            invite;
    };

    /// Codes are drawn with `codeText`.
    PortOnline(gpu2d::ui::Navigator& navigator, gpu2d::ui::Typesetter& codeText,
               audio::SdlSoundPlayer& sounds, PortSession& ports, KeyboardPad& keyboard,
               Hooks hooks);

    /// Play online on `game`'s page: host or join, or how it stands when the game runs already.
    void offer(const library::Game& game);
    /// Joins the online game of `code` with `game`, started for it unless it runs.
    /// `given` holds the files the host shared for it.
    void join(const library::Game& game, std::string code, std::filesystem::path given = {});
    /// How `game`'s online game stands, in a word or two; nothing unless it runs and has one.
    [[nodiscard]] std::optional<std::string> standing(const library::Game& game) const;
    /// Opens the card of `game`, which runs.
    void open(const library::Game& game);
    [[nodiscard]] bool isOpen() const;
    /// Once a frame: the card goes with its game.
    void service();

    [[nodiscard]] Page shown() const override;
    [[nodiscard]] const std::string& replyDraft() const override {
        return replyDraft_;
    }
    void editReply(std::string text) override {
        replyDraft_ = std::move(text);
    }
    void submitReply() override;
    void copyCode() override;
    void act(const std::string& offer) override;
    void close() override;

  private:
    /// Has `game` go where `go` says: asked where it runs, else started into it.
    void go(const library::Game& game, const port::Go& go);
    void askCode(const library::Game& game);
    void submitCode();
    void closeCode();
    void closeScreen(std::string_view id);

    gpu2d::ui::Navigator& navigator_;
    gpu2d::ui::Typesetter& codeText_;
    audio::SdlSoundPlayer& sounds_;
    PortSession& ports_;
    KeyboardPad& keyboard_;
    Hooks hooks_;
    /// The game of the open card.
    std::optional<library::Game> game_;
    /// The game a friend's code is typed for.
    std::optional<library::Game> joining_;
    std::string codeDraft_;
    std::string replyDraft_;
};

} // namespace opensu::app
