// install_desk — where the installs paired openSUs ask of this one meet its main loop: the
// listener hands over what was asked, cancelled and answered, and reads back how each stands as
// the loop last reported it. An install belongs to the one that asked for it and is kept until that
// one has been told how it ended, so an asker that left finds it again. A licence question nobody
// answers within `licencePatience` counts as declined, since an install held up holds up every one
// queued behind it. Safe from any thread.
#pragma once

#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "install_wire.hpp"
#include "peer_book.hpp"

namespace opensu::lan {

class InstallDesk {
  public:
    using Clock = std::chrono::steady_clock;
    static constexpr std::chrono::minutes licencePatience{10};

    // The listener's side.
    /// `peer` asks for `game`; asked again while it is under way, it goes on. False with `refusal`
    /// when another openSU's ask for it is.
    [[nodiscard]] bool ask(const Peer& peer, const std::string& game, std::string& refusal);
    /// `peer` calls off its install of `game`; false when it has none under way.
    [[nodiscard]] bool cancel(const Peer& peer, const std::string& game);
    /// `peer`'s player answers the licence agreement of its `game`; false when none is asked.
    [[nodiscard]] bool answer(const Peer& peer, const wire::LicenceAnswer& answer);
    /// How `peer`'s installs stand; the ended ones it has `seen` are let go first.
    [[nodiscard]] std::vector<wire::InstallStatus> standing(const Peer& peer,
                                                            const wire::InstallsSeen& seen);

    // The main loop's side.
    struct Order {
        enum class Kind : std::uint8_t { Install, Cancel, Accept, Decline };
        Kind kind{Kind::Install};
        std::string game;
        /// The openSU that asks.
        std::string by;
    };
    /// What was asked since the last call, in order.
    [[nodiscard]] std::vector<Order> take(Clock::time_point now);
    /// The games under way that a peer asked for.
    [[nodiscard]] std::vector<std::string> live() const;
    /// Whether `game`'s install under way is a peer's, whose player answers its questions.
    [[nodiscard]] bool asked(std::string_view game) const;
    /// How the install of `status.game` stands now.
    void report(wire::InstallStatus status, Clock::time_point now);

  private:
    struct Ask {
        std::string peerId;
        wire::InstallStatus status;
        /// When the licence question was put; only while it waits.
        Clock::time_point licenceSince{};
        /// Its answer is on its way to the job.
        bool answered{false};
    };

    /// The ask for `game` under way, else null. Under `mutex_`.
    [[nodiscard]] Ask* find(std::string_view game);
    /// The ask for `game` under way when it is `peer`'s, else null. Under `mutex_`.
    [[nodiscard]] Ask* findOf(const Peer& peer, std::string_view game);

    mutable std::mutex mutex_;
    std::vector<Ask> asks_;
    std::vector<Order> orders_;
};

} // namespace opensu::lan
