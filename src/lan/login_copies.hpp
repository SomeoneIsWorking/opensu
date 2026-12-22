// login_copies — the owner's half of a paired openSU copying one of this openSU's store sign-ins
// (Steam, Epic, GOG): a `PeerAsk` put to the player (Decline or Allow). An ask for a store with
// nothing to give is refused before the player is asked (`Source::missing`), and the sign-in is
// exported only when an allowed asker collects its verdict, which carries it. It is a secret: never
// logged or kept here. Safe from any thread: the LAN listener's and the loop.
#pragma once

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "peer_ask.hpp"
#include "peer_book.hpp"
#include "wire.hpp"

namespace opensu::lan {

class LoginCopies {
  public:
    using Clock = std::chrono::steady_clock;
    /// This openSU's sign-ins. Both are called on the listener's thread; empty when this openSU
    /// gives none.
    struct Source {
        /// Why there is no sign-in of `store` to give; empty when there is one.
        std::function<std::string(wire::LoginStore store)> missing{};
        /// The sign-in of `store`, a secret; nothing with why there is none.
        std::function<std::optional<std::string>(wire::LoginStore store, std::string& why)>
            exported{};
    };

    explicit LoginCopies(Source source) : source_{std::move(source)} {
    }

    /// `peer` asks for the sign-in of `store`. False with `refusal` when there is none to give or
    /// another ask waits for the player; the same ask again keeps its place.
    [[nodiscard]] bool ask(const Peer& peer, wire::LoginStore store, Clock::time_point now,
                           std::string& refusal);
    /// The verdict on `peerId`'s ask for `store`, with the sign-in once allowed; nothing when no
    /// such ask is under way. An allowed sign-in that cannot be read is declined with why.
    [[nodiscard]] std::optional<wire::LoginVerdict>
    status(std::string_view peerId, wire::LoginStore store, Clock::time_point now);

    /// What the player is asked.
    struct Question {
        Peer peer;
        wire::LoginStore store{wire::LoginStore::Steam};

        bool operator==(const Question&) const = default;
    };
    /// The ask that waits for the player.
    [[nodiscard]] std::optional<Question> question(Clock::time_point now) const;
    /// The player's answer to `asked`; false when it is no longer asked.
    [[nodiscard]] bool decide(const Question& asked, bool allow, Clock::time_point now);

  private:
    Source source_;
    PeerAsk<wire::LoginStore> asks_;
};

} // namespace opensu::lan
