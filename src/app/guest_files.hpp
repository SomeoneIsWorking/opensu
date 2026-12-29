// guest_files — what a game here asks its player for, when that player plays it from another
// openSU: the host tells that one (`/lan/play/files`), whose card (`HostFiles`) drives the choice
// here step by step (`/lan/play/files/step`), so the files looked at and checked are this
// machine's.
#pragma once

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

#include "lan/peer_book.hpp"
#include "lan/wire.hpp"
#include "path_choice.hpp"

namespace opensu::app {

class GuestFiles {
  public:
    /// Tells the paired openSU `peerId`, `refused` called with why off the loop when it was not
    /// taken; false when nothing can be sent now.
    using Pass = std::function<bool(const std::string& peerId, const lan::wire::FileAsk& ask,
                                    std::function<void(std::string)> refused)>;
    /// The player's answer; no choice is a cancel.
    struct Outcome {
        std::optional<PathChoice::Choice> choice;
    };

    explicit GuestFiles(Pass pass) : pass_{std::move(pass)} {
    }

    /// Puts request `id` to the player at `peerId`. Main loop only, as all but `step`.
    void begin(const std::string& peerId, std::uint64_t id, PathChoice::Request request);
    /// Takes the request back from there.
    void withdraw();
    /// Sends what waits to be sent; each turn of the loop.
    void service();
    /// The answer to the request, once.
    [[nodiscard]] std::optional<Outcome> outcome();
    /// The player there cannot be asked about request `id`.
    [[nodiscard]] bool refused(std::uint64_t id) const;

    /// A step of `peer`'s player: how the choice stands after it, or nothing with `why`. On the
    /// LAN listener's thread.
    [[nodiscard]] std::optional<lan::wire::FileReply>
    step(const lan::Peer& peer, const lan::wire::FileStep& step, std::string& why);

  private:
    struct Held {
        std::string to;
        std::uint64_t id{};
        PathChoice choice;
        std::optional<Outcome> outcome;
    };
    struct Message {
        std::string to;
        lan::wire::FileAsk ask;
    };
    /// What the sending thread reports.
    struct News {
        std::mutex mutex;
        /// The last request that was not taken.
        std::optional<std::uint64_t> refused;
    };

    Pass pass_;
    std::deque<Message> unsent_;
    std::mutex mutex_;
    std::optional<Held> held_;
    std::shared_ptr<News> news_{std::make_shared<News>()};
};

} // namespace opensu::app
