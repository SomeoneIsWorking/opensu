// close_asks — a paired openSU's asks to close a game running or suspended here (`/lan/close`). The
// profile playing it closes it from any device as if it sat here, nobody asked: a profile linked
// with one in its seats. Another profile is refused; it may ask to join instead. The game is closed
// on the loop through `close`, saved first when it runs on a built-in core, and the asker hears
// "closed" once it no longer runs here, or why it did not close.
#pragma once

#include <functional>
#include <map>
#include <mutex>
#include <string>

#include "lan/peer_book.hpp"
#include "lan/wire.hpp"

namespace opensu::app {

class CloseAsks {
  public:
    /// Closes the game `id` here, saving it first where it can; why it did not, or empty.
    using Close = std::function<std::string(const std::string& id)>;

    explicit CloseAsks(Close close) : close_{std::move(close)} {
    }

    /// The titles of the games running or suspended here now, by id. Main loop.
    void playing(std::map<std::string, std::string> open);

    /// `peer` closes `gameId`; how that stands. Listener thread.
    [[nodiscard]] lan::wire::PlayVerdict ask(const lan::Peer& peer, const std::string& gameId);

    /// Closes the game when it was asked to. Main loop.
    void service();

  private:
    Close close_;
    mutable std::mutex mutex_;
    std::map<std::string, std::string> open_;
    /// A close a peer waits for, with why it failed once it did.
    struct Waiting {
        std::string gameId;
        std::string why;
        /// Asked for and not yet begun.
        bool due{true};
    };
    /// By the peer's id.
    std::map<std::string, Waiting> waiting_;
};

} // namespace opensu::app
