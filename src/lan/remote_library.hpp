// remote_library — the games of the paired openSUs on the LAN as this one's catalog lists
// them: each a `Source::Remote` game marked with its host and its id there, its cover the one the
// host sent; starting one asks that host to stream it (`app::RemotePlay`). The LAN node fills it as
// hosts answer; the catalog's provider reads it. A paired host that does not answer keeps its last
// listing, offline, kept in a file across starts with covers relative to its folder. Safe from any
// thread.
#pragma once

#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <vector>

#include "library/game.hpp"
#include "peer_book.hpp"
#include "wire.hpp"

namespace opensu::lan {

/// Where the pictures a host sent of a game are kept here; empty for none.
struct RemotePictures {
    std::filesystem::path cover{};
    std::filesystem::path icon{};
    std::filesystem::path wide{};
    std::filesystem::path logo{};
};

/// `listed` on `host` with its `pictures`, at `home` on that host's Home: one
/// version per way it can be launched there, each unavailable with `hosting` when that host
/// cannot stream. `self` is this openSU's id, by which it knows itself among the devices playing
/// it.
[[nodiscard]] std::vector<library::Game>
remoteVersions(const Peer& host, const wire::ListedGame& listed, const RemotePictures& pictures,
               const std::string& hosting, std::optional<std::size_t> home,
               std::string_view self = {});

class RemoteLibrary {
  public:
    RemoteLibrary() = default;
    /// Keeps its listing in `file`, read now with every host offline.
    explicit RemoteLibrary(std::filesystem::path file);

    [[nodiscard]] std::vector<library::Game> games() const;
    /// Lists `games` from now on, and nothing else; true when that changed what is listed.
    bool replace(std::vector<library::Game> games);
    /// What the hosts asked for their games answered.
    struct Answers {
        std::vector<library::Game> games;
        /// The ids of the hosts that answered, those that listed none too.
        std::set<std::string> hosts;
    };
    /// Lists the games of the hosts that answered; the other `paired` hosts' stay listed as
    /// offline. True when that changed what is listed.
    bool update(Answers online, const std::vector<Peer>& paired);

  private:
    void save() const;

    std::filesystem::path file_;
    mutable std::mutex mutex_;
    std::vector<library::Game> games_;
};

/// The catalog's provider of `library`'s games.
[[nodiscard]] std::unique_ptr<library::Provider>
remoteProvider(std::shared_ptr<const RemoteLibrary> library);

} // namespace opensu::lan
