// launch_questions — what a game's launch asks (which way to start, a licence, a consent) put to
// the player who starts it. A game started here for a paired openSU asks there: the host passes
// the question (`/lan/play/question`) and takes the answer (`/lan/play/answer`), and asks here
// itself when the question cannot be passed or the player leaves. `PanelFlow` shows either.
#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

#include "lan/peer_book.hpp"
#include "lan/wire.hpp"
#include "launch_mailbox.hpp"

namespace opensu::app {

class LaunchQuestions {
  public:
    struct Hooks {
        /// Passes `question` to the paired openSU `peerId`, `refused` called with why off the loop
        /// when it was not taken; false when it cannot be passed now.
        std::function<bool(const std::string& peerId, const lan::wire::LaunchQuestion& question,
                           std::function<void(std::string)> refused)>
            pass;
        /// Sends host `hostId` the player's answer, `refused` and false as with `pass`.
        std::function<bool(const std::string& hostId, const lan::wire::LaunchAnswer& answer,
                           std::function<void(std::string)> refused)>
            answer;
        /// Tells the player something; `error` marks a failure.
        std::function<void(const std::string& text, bool error)> say;
    };

    LaunchQuestions(LaunchMailbox& mailbox, Hooks hooks)
        : mailbox_{mailbox}, hooks_{std::move(hooks)} {
    }

    /// `playedFrom` is the paired openSU whose player started the game here, `streamingFrom` the
    /// host the game here streams from, each empty for none. Every frame, main loop only.
    void service(const std::string& playedFrom, const std::string& streamingFrom);
    /// The question for the player here. Main loop only.
    [[nodiscard]] std::optional<LaunchMailbox::Question> next() const;
    /// The player's answer to the question about `gameId`. Main loop only.
    void answer(const std::string& gameId, launch::SteamLaunchReply reply);

    /// `host` passes `question`: why the player here will not be asked, or nothing. On the LAN
    /// listener's thread.
    [[nodiscard]] std::optional<std::string> passed(const lan::Peer& host,
                                                    const lan::wire::LaunchQuestion& question);
    /// `peer` answers the question passed to it: why that was not taken, or nothing. On the LAN
    /// listener's thread.
    [[nodiscard]] std::optional<std::string> answeredThere(const lan::Peer& peer,
                                                           const lan::wire::LaunchAnswer& answer);

  private:
    /// A question of a game here and the openSU it was passed to, empty once it is asked here.
    struct Passed {
        LaunchMailbox::Question question;
        std::string to;
    };
    /// A question of a game that streams here.
    struct Received {
        lan::Peer host;
        LaunchMailbox::Question question;
    };
    /// What the asking threads report.
    struct News {
        std::mutex mutex;
        std::optional<LaunchMailbox::Question> unpassed;
        std::string unanswered;
    };

    LaunchMailbox& mailbox_;
    Hooks hooks_;
    mutable std::mutex mutex_;
    std::string streamingFrom_;
    std::optional<Passed> passed_;
    std::optional<Received> received_;
    std::shared_ptr<News> news_{std::make_shared<News>()};
};

} // namespace opensu::app
