// remote_installs — installing games on paired openSUs from this one, on a thread of its own: the
// store games each one in reach could install and has not, read again when its listing says they
// changed (`Listing::installs`), their covers fetched as they are shown; and the installs this one
// asked for there, asked about every second while any is under way. The host does the work and goes
// on without this one, so the first answer of a host back in reach finds them again.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "install_wire.hpp"
#include "wire.hpp"

namespace opensu::lan {

class RemoteInstalls {
  public:
    /// A paired openSU in reach that lets this one install there.
    struct Host {
        std::string id;
        std::string name;
        /// Its `Listing::installs`.
        std::string revision;

        bool operator==(const Host&) const = default;
    };
    struct Setup {
        /// Asks `hostId`: the answer's body, or nothing with `error`.
        std::function<std::optional<std::string>(
            const std::stop_token& stop, const std::string& hostId, std::string_view method,
            std::string_view route, const std::string& body, std::string& error)>
            ask;
        /// Fetches `hostId`'s cover `token` into `folder`; empty when it cannot be had.
        std::function<std::filesystem::path(const std::stop_token& stop, const std::string& hostId,
                                            const std::string& token,
                                            const std::filesystem::path& folder)>
            cover;
        /// The covers are kept in `<covers>/<host>/installable`.
        std::filesystem::path covers;
    };

    explicit RemoteInstalls(Setup setup);
    ~RemoteInstalls();
    RemoteInstalls(const RemoteInstalls&) = delete;
    RemoteInstalls& operator=(const RemoteInstalls&) = delete;
    RemoteInstalls(RemoteInstalls&&) = delete;
    RemoteInstalls& operator=(RemoteInstalls&&) = delete;

    /// The hosts in reach now; called each time they were asked.
    void reach(std::vector<Host> hosts);

    using Games = std::shared_ptr<const std::vector<wire::ListedGame>>;
    struct Offer {
        Host host;
        /// Null until its first answer.
        Games games;
        /// Why the games could not be read.
        std::string problem;
    };
    /// What each host in reach could install.
    [[nodiscard]] std::vector<Offer> offers() const;

    /// An install asked for on a host.
    struct Job {
        std::string hostId;
        std::string hostName;
        wire::InstallStatus status;
        /// The host does not answer now; it goes on there.
        bool away{false};

        bool operator==(const Job&) const = default;
    };
    /// Every install asked for, those a host still knew of from an earlier run too.
    [[nodiscard]] std::vector<Job> jobs() const;
    /// Grows whenever `offers`, `jobs` or `cover` may say something else.
    [[nodiscard]] std::uint64_t changes() const noexcept {
        return changes_.load();
    }

    /// Asks `host` to install its game `game`; a refusal ends the job failed with the host's words.
    void install(const Host& host, const std::string& game, const std::string& title);
    void cancel(const std::string& hostId, const std::string& game);
    /// The player's answer to the licence agreement of `game` on `hostId`.
    void answer(const std::string& hostId, const std::string& game, bool accept);
    /// Why a cancel or an answer did not reach its host, each once.
    [[nodiscard]] std::vector<std::string> takeProblems();

    /// Asks for `hostId`'s cover `token`, the latest asked for first.
    void wantCover(const std::string& hostId, const std::string& token);
    /// The cover `token` of `hostId`; nothing until it was fetched, empty when it cannot be had.
    [[nodiscard]] std::optional<std::filesystem::path> cover(const std::string& hostId,
                                                             const std::string& token) const;

  private:
    using Clock = std::chrono::steady_clock;
    struct Command {
        std::string_view route;
        std::string hostId;
        std::string game;
        std::string body;
    };
    struct Shelf {
        std::string revision;
        Games games;
        std::string problem;
    };
    using CoverKey = std::pair<std::string, std::string>;

    void run(const std::stop_token& stop);
    void perform(const Command& command, const std::stop_token& stop);
    /// Asks `hostId` how the installs asked for there stand.
    void poll(const std::string& hostId, const std::stop_token& stop);
    void list(const Host& host, const std::stop_token& stop);
    void fetchCover(const CoverKey& wanted, const std::stop_token& stop);
    /// Deletes `hostId`'s kept covers of games it no longer lists.
    void pruneCovers(const std::string& hostId, const std::vector<wire::ListedGame>& games) const;
    [[nodiscard]] std::filesystem::path folderOf(const std::string& hostId) const;
    void post(Command command);
    void changed() noexcept {
        ++changes_;
    }
    // Under `mutex_`.
    [[nodiscard]] const Host* hostIn(const std::string& hostId) const;
    [[nodiscard]] Job* jobOf(const std::string& hostId, std::string_view game);
    void merge(const Host& host, const std::vector<wire::InstallStatus>& standing);
    /// A game installed there is not offered again, before the host's new list says so.
    void unlist(const std::string& hostId, const std::string& game);
    /// The hosts in reach with an install under way, or an ended one to tell them was seen.
    [[nodiscard]] std::set<std::string> watched() const;

    Setup setup_;
    std::atomic<std::uint64_t> changes_{0};
    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    std::vector<Host> hosts_;
    std::map<std::string, Shelf> shelves_;
    std::vector<Job> jobs_;
    /// By host, the ended installs it has yet to hear were seen here.
    std::map<std::string, std::set<std::string>> seen_;
    std::deque<Command> commands_;
    std::set<std::string> pollDue_;
    std::vector<CoverKey> coversWanted_;
    /// Fetched covers, empty for one that could not be had.
    std::map<CoverKey, std::filesystem::path> covers_;
    std::vector<std::string> problems_;
    Clock::time_point nextPoll_{};
    /// Last, so it stops before what it reads goes.
    std::jthread worker_;
};

} // namespace opensu::lan
