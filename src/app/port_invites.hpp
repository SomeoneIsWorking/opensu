// port_invites — invitations between paired openSUs to a fan port's own online game (sdk/port),
// over their sealed link: the host's code sent to one of them (`send`), and one that came here
// (`received`), which waits for the player for `RemotePlay::askPatience` and is asked by
// `TogetherQuestions`. Join starts the port here straight into the game with the code, which is
// shown to nobody and never logged. Files the host's port gives for the game (`Hooks::give`) come
// first, once the player said yes.
#pragma once

#include <chrono>
#include <filesystem>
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
        /// Gives the friends invited what `game` shares for its online game now, and itself where
        /// its makers do: `invitation` says so.
        std::function<void(const library::Game& game, lan::wire::PortInvitation& invitation)> give;
        /// Takes `given` from `peer` for `title`, kept under `name`, its programs able to run or
        /// not, and calls `here` with the folder it is in.
        std::function<void(const lan::Peer& peer, const lan::wire::Given& given,
                           const std::string& title, const std::string& name, bool programs,
                           std::function<void(const std::filesystem::path& folder)> here)>
            take;
        /// Why `program` cannot be installed here; empty when it can.
        std::function<std::string(const lan::wire::PortProgram& program)> refusal;
        /// Installs `program` from `arrived`, and reads the games again; why not, or empty.
        std::function<std::string(const std::filesystem::path& arrived,
                                  const lan::wire::PortProgram& program)>
            install;
        /// Joins the online game of `code` with `game`, started for it unless it runs, and with the
        /// files in `given`, empty for none.
        std::function<void(const library::Game& game, const std::string& code,
                           const std::filesystem::path& given)>
            join;
    };
    /// An invitation that waits for the player here.
    struct Waiting {
        lan::Peer peer;
        std::string title;
        /// The files that come with it.
        lan::wire::Given given;
        /// The port itself, which is not here; an empty id when it is.
        lan::wire::Given port{};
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

    /// Why the port of `invitation`, which is not here, does not come from its host; empty when it
    /// does.
    [[nodiscard]] std::string absence(const lan::wire::PortInvitation& invitation) const;
    /// Joins with `game`, once what comes for it is here.
    void join(const Received& invited, const library::Game& game);
    /// Joins the game installed for `installing_` once the catalog has it.
    void joinInstalled();
    /// The installed port with the online game `invitation` is to.
    [[nodiscard]] std::optional<library::Game>
    gameOf(const lan::wire::PortInvitation& invitation) const;

    Hooks hooks_;
    std::shared_ptr<Refusals> refusals_{std::make_shared<Refusals>()};
    mutable std::mutex mutex_;
    std::vector<Received> received_;
    /// Said yes to, its port installed just now; `at` is when.
    std::optional<Received> installing_;
};

} // namespace opensu::app
