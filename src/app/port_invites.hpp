// port_invites — invitations between paired openSUs to a fan port's own online game (sdk/port),
// over their sealed link: the host's code sent to one of them (`send`), and one that came here
// (`received`), which waits for the player for `RemotePlay::askPatience` and is asked by
// `TogetherQuestions`. Join starts the port here straight into the game with the code, which is
// shown to nobody and never logged.
#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "lan/peer_book.hpp"
#include "lan/wire.hpp"
#include "library/game.hpp"

namespace opensu::app {

class PortInvites {
  public:
    struct Hooks {
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// Has the paired openSU `peerId` asked, `refused` called with why off the loop when it
        /// will not be; false when it cannot be told now.
        std::function<bool(const std::string& peerId, const lan::wire::PortInvitation& invitation,
                           std::function<void(std::string)> refused)>
            send;
        /// The games of this catalog.
        std::function<const std::vector<library::Game>&()> games;
        /// Joins the online game of `code` with `game`, started for it unless it runs.
        std::function<void(const library::Game& game, const std::string& code)> join;
    };
    /// An invitation that waits for the player here.
    struct Waiting {
        lan::Peer peer;
        std::string title;
    };

    explicit PortInvites(Hooks hooks) : hooks_{std::move(hooks)} {
    }

    /// Invites `peer` to `game`'s online game, which it joins with `code`. Main loop only.
    void send(const lan::Peer& peer, const library::Game& game, const std::string& code);
    /// `peer` invites this one. On the LAN listener's thread.
    void received(const lan::Peer& peer, const lan::wire::PortInvitation& invitation);
    /// Once a frame: what came of the invitations sent is said, those that lapsed go, and one to a
    /// game that is not here is told of and goes. Main loop only.
    void service();
    /// The oldest that waits for an answer. Main loop only.
    [[nodiscard]] std::optional<Waiting> next() const;
    /// The player's answer to `peerId`'s. Main loop only.
    void answer(const std::string& peerId, bool join);

  private:
    using Clock = std::chrono::steady_clock;
    struct Received {
        lan::Peer peer;
        lan::wire::PortInvitation invitation;
        Clock::time_point at;
    };
    /// Outlives this for a call still under way.
    struct Refusals {
        std::mutex mutex;
        std::vector<std::string> texts;
    };

    /// The installed port with the online game `invitation` is to.
    [[nodiscard]] std::optional<library::Game>
    gameOf(const lan::wire::PortInvitation& invitation) const;

    Hooks hooks_;
    std::shared_ptr<Refusals> refusals_{std::make_shared<Refusals>()};
    mutable std::mutex mutex_;
    std::vector<Received> received_;
};

} // namespace opensu::app
