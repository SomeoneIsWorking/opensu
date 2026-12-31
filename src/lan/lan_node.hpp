// lan_node — this openSU on the LAN while the player has LAN on: its book of paired peers,
// its listener, its DNS-SD announcement and browsing, the pairing it hosts and the one it asks for,
// its paired peers as targets of `save_sync::SaveSync` for the profiles linked with each
// (`PeerSaveTarget`, the group `lan`), the copies of its profiles they ask for (`ProfileCopies`)
// and those it asks of them, the store sign-ins they ask for (`LoginCopies`) and the one it copies
// from them, and a worker that keeps the paired peers' games in
// `RemoteLibrary` while they are announced (again when one comes or goes, a pairing changes, and
// every minute), their covers cached under `coverCache`; a paired peer's request to play a game
// here goes to `play`, and this one asks a host to play one of its games (`askToPlay`). It offers
// its ROMs to paired peers (`RomShelf`) and imports theirs (`romsOf`, `imports`). It installs games
// on the peers that let it (`RemoteInstalls`) and takes their asks to (`InstallDesk`). A pairing
// is one secret both sides keep, so each lists the other's games. Made on the shell's loop and
// asked from it; its own threads only fill what it reports.
#pragma once

#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include "cover_desk.hpp"
#include "dns_sd.hpp"
#include "fileio/instance_lock.hpp"
#include "guest_pairing.hpp"
#include "host_pairing.hpp"
#include "install_desk.hpp"
#include "install_shelf.hpp"
#include "lan_listener.hpp"
#include "net/web_client.hpp"
#include "netplay_asks.hpp"
#include "peer_book.hpp"
#include "peer_client.hpp"
#include "profile_copies.hpp"
#include "remote_installs.hpp"
#include "remote_library.hpp"
#include "rom_import.hpp"
#include "rom_shelf.hpp"
#include "save_sync/save_sync.hpp"
#include "secrets/secret_store.hpp"
#include "shared_library.hpp"

namespace opensu::lan {

class LanNode {
  public:
    struct Setup {
        std::filesystem::path bookFile;
        /// Held while the node runs; another node holding it keeps this one off the LAN.
        std::filesystem::path lockFile;
        secrets::SecretStore secrets;
        std::filesystem::path coverCache;
        std::string name;
        /// The listener's port; 0 for a free one.
        std::uint16_t port{0};
        std::shared_ptr<RemoteLibrary> remote;
        /// What `remote` lists changed, or a peer unpaired itself; called on a thread of the
        /// node's.
        std::function<void()> changed;
        /// The shared saves the paired peers are targets of while the node runs; it outlives the
        /// node.
        save_sync::SaveSync& saves;
        /// The profiles here, copied to the peers, whose linked ones' saves they are asked for and
        /// given.
        profiles::ProfileBook& profiles;
        /// A paired peer asks to play a listed game here (`LanListener::Sources::play`); empty
        /// refuses every such request.
        decltype(LanListener::Sources::play) play;
        /// How a peer's ask to join the game here stands (`LanListener::Sources::playStatus`).
        decltype(LanListener::Sources::playStatus) playStatus;
        /// A peer's ask to close the game here (`LanListener::Sources::close`).
        decltype(LanListener::Sources::close) close;
        /// A peer invites this one to its game (`LanListener::Sources::invited`).
        decltype(LanListener::Sources::invited) invited;
        /// A peer invites this one to a port's online game (`LanListener::Sources::portInvited`).
        decltype(LanListener::Sources::portInvited) portInvited;
        /// A peer's battery runs low (`LanListener::Sources::batteryLow`).
        decltype(LanListener::Sources::batteryLow) batteryLow;
        /// An ask to join passed here, and the answer to one passed on
        /// (`LanListener::Sources::joinAsked`, `joinAnswered`).
        decltype(LanListener::Sources::joinAsked) joinAsked;
        decltype(LanListener::Sources::joinAnswered) joinAnswered;
        /// A launch's question passed here, and the answer to one passed on
        /// (`LanListener::Sources::launchAsked`, `launchAnswered`).
        decltype(LanListener::Sources::launchAsked) launchAsked;
        decltype(LanListener::Sources::launchAnswered) launchAnswered;
        /// A file request of the game played here from a host, and a step on one passed on
        /// (`LanListener::Sources::fileAsked`, `fileStepped`).
        decltype(LanListener::Sources::fileAsked) fileAsked;
        decltype(LanListener::Sources::fileStepped) fileStepped;
        /// The frame generation shaders a peer asks for (`LanListener::Sources::frameGenModules`).
        decltype(LanListener::Sources::frameGenModules) frameGenModules;
        /// This openSU's store sign-ins, for a peer its player lets copy one; empty refuses every
        /// such ask.
        LoginCopies::Source logins;
        /// Where ROMs being imported are staged, where each one taken goes, and when an import's
        /// progress changes (`RomImport::Setup`; this node gives its id and the hosts' links).
        RomImport::Setup roms;
        /// Announces this openSU and finds the others.
        std::function<std::unique_ptr<ServiceDiscovery>(const Announcement&, std::string&)>
            discovery{startDiscovery};
        /// A request came to the listener (`LanListener::Sources::heard`).
        decltype(LanListener::Sources::heard) heard;
    };

    /// Starts listening, announcing and browsing; throws `std::runtime_error` when the book
    /// cannot be kept. A listener or announcement that cannot start is reported by `status`.
    explicit LanNode(Setup setup);
    ~LanNode();
    LanNode(const LanNode&) = delete;
    LanNode& operator=(const LanNode&) = delete;
    LanNode(LanNode&&) = delete;
    LanNode& operator=(LanNode&&) = delete;

    struct Status {
        /// The service instance it is announced as: its name unless another has that one.
        std::string name;
        std::uint16_t port{0};
        /// Why it cannot be found or reached; empty when it can.
        std::string problem;

        bool operator==(const Status&) const = default;
    };
    [[nodiscard]] Status status() const;
    [[nodiscard]] const std::string& id() const noexcept {
        return book_.id();
    }
    [[nodiscard]] std::vector<Sighting> sightings() const;
    [[nodiscard]] std::vector<Peer> paired() const {
        return book_.paired();
    }
    [[nodiscard]] std::optional<Peer> find(const std::string& peerId) const {
        return book_.find(peerId);
    }
    /// Shares the installed games among `games` with paired peers from now on, with why they
    /// cannot be streamed from here (`hosting`, empty when they can) and the ids on Home in its
    /// order (`home`). The paired, announced
    /// openSUs are told to read the listing again when it changed.
    void share(const std::vector<library::Game>& games, std::string hosting,
               const std::vector<std::string>& home);
    /// The guests' asks about a listed game's cover and match.
    [[nodiscard]] CoverDesk& covers() noexcept {
        return covers_;
    }
    /// What `hostId` offers as a cover of its game `ask.game`. Blocks for the call, so never on
    /// the loop. Nothing with `error` when it is gone, unpaired or refuses.
    [[nodiscard]] std::optional<wire::CoverOffersAnswer> coverOffers(const std::stop_token& stop,
                                                                     const std::string& hostId,
                                                                     const wire::CoverAsk& ask,
                                                                     std::string& error) const;
    /// Hands `hostId` a pick among those covers. Blocks for the call.
    [[nodiscard]] bool pickCover(const std::stop_token& stop, const std::string& hostId,
                                 const wire::CoverPick& pick, std::string& error) const;
    /// Tells `hostId` what its game is. Blocks for the call.
    [[nodiscard]] bool matchGame(const std::stop_token& stop, const std::string& hostId,
                                 const wire::GameMatch& match, std::string& error) const;
    /// The thumbnail `hostId` offers as `token`, fetched as needed; empty when it cannot be had.
    [[nodiscard]] std::filesystem::path offeredCover(const std::stop_token& stop,
                                                     const std::string& hostId,
                                                     const std::string& token) const;
    /// The copy of a profile here a paired peer asks for that waits for the player.
    [[nodiscard]] std::optional<ProfileCopies::Question> copyQuestion() const {
        return copies_.question(ProfileCopies::Clock::now());
    }
    /// The player's answer to `peerId`'s ask for `profileId`. False with `error` when an allowed
    /// copy's link could not be kept, which the peer is then told was declined.
    [[nodiscard]] bool answerCopy(const std::string& peerId, const std::string& profileId,
                                  bool allow, std::string& error) {
        return copies_.decide(peerId, profileId, allow, ProfileCopies::Clock::now(), error);
    }

    /// The paired openSU's ask for a store sign-in of this one that waits for the player.
    [[nodiscard]] std::optional<LoginCopies::Question> loginQuestion() const {
        return logins_.question(LoginCopies::Clock::now());
    }
    /// The player's answer to `asked`; false when it lapsed.
    [[nodiscard]] bool answerLogin(const LoginCopies::Question& asked, bool allow) {
        return logins_.decide(asked, allow, LoginCopies::Clock::now());
    }

    // Asked of the paired, announced openSU `hostId`. Each blocks for the call, so never on
    // the loop, and is nothing or false with `error` when it is gone, unpaired or refuses, or
    // without one when `stop` ended the call.
    /// Its profiles, each saying whether it is linked with this one.
    [[nodiscard]] std::optional<std::vector<wire::ListedProfile>>
    profilesOf(const std::stop_token& stop, const std::string& hostId, std::string& error) const;
    /// The frame generation shaders `hostId` sends (`wire::frameGenModulesRoute`). Blocks for the
    /// call, so never on the loop. Nothing with `error` when it is gone, unpaired or has none.
    [[nodiscard]] std::optional<std::string> frameGenModulesOf(const std::stop_token& stop,
                                                               const std::string& hostId,
                                                               std::string& error) const;
    /// Asks it for a copy of its profile `profileId`, which its player is asked about.
    [[nodiscard]] bool askCopy(const std::stop_token& stop, const std::string& hostId,
                               const std::string& profileId, std::string& error) const;
    /// How the ask for `profileId` stands there.
    [[nodiscard]] std::optional<wire::CopyVerdict> copyStatus(const std::stop_token& stop,
                                                              const std::string& hostId,
                                                              const std::string& profileId,
                                                              std::string& error) const;
    /// Asks it for its sign-in of `store`, which its player is asked about, and waits for the
    /// answer, asked every second for as long as its player may take: the sign-in exported there, a
    /// secret.
    [[nodiscard]] std::optional<std::string> copyLogin(const std::stop_token& stop,
                                                       const std::string& hostId,
                                                       wire::LoginStore store,
                                                       std::string& error) const;
    /// Drops the link of `profileId` with `peerId` here, then tells it to drop it too when it is
    /// announced; both keep the profile. False with `error` when it could not be dropped here.
    [[nodiscard]] bool unlink(const std::stop_token& stop, const std::string& peerId,
                              const std::string& profileId, std::string& error) const;

    /// Offers the ROMs and BIOS files of `contents` to paired peers from now on.
    void shareRoms(RomShelf::Contents contents) {
        shelf_.share(std::move(contents));
    }
    /// The files a game here gives the peers invited to its online game (`RomShelf::give`).
    [[nodiscard]] RomShelf& shelf() noexcept {
        return shelf_;
    }
    /// The ROMs and installs the paired, announced openSU `hostId` offers. Blocks for the
    /// call, so never on the loop. Nothing with `error` when it is gone, unpaired or refuses;
    /// nothing without one when `stop` ended the call.
    [[nodiscard]] std::optional<wire::Shelf>
    romsOf(const std::stop_token& stop, const std::string& hostId, std::string& error) const;
    /// The installs `hostId` offers, without its ROMs, which it may still be walking; blocks and
    /// fails as `romsOf` does.
    [[nodiscard]] std::optional<std::vector<wire::InstallCopy>>
    installsOf(const std::stop_token& stop, const std::string& hostId, std::string& error) const;
    /// The files of install `installId` that `hostId` lists; blocks and fails as `romsOf` does.
    [[nodiscard]] std::optional<std::vector<wire::RomFile>>
    installFilesOf(const std::stop_token& stop, const std::string& hostId,
                   const std::string& installId, std::string& error) const;
    /// `length` bytes (at most `wire::romChunkBytes`) from `offset` of file `path` of that
    /// install; blocks and fails as `romsOf` does.
    [[nodiscard]] std::optional<std::string>
    installChunkOf(const std::stop_token& stop, const std::string& hostId,
                   const std::string& installId, const std::string& path, std::uint64_t offset,
                   std::uint64_t length, std::string& error) const;
    /// The ROMs being imported from paired peers.
    [[nodiscard]] RomImport& imports() noexcept {
        return *imports_;
    }
    [[nodiscard]] const RomImport& imports() const noexcept {
        return *imports_;
    }

    /// Offers `games`, the store games this openSU could install and has not, to the paired
    /// peers; they read the list again when it changed.
    void shareInstallable(const std::vector<library::Game>& games);
    /// The installs paired openSUs ask of this one.
    [[nodiscard]] InstallDesk& installDesk() noexcept {
        return installDesk_;
    }
    /// What the paired openSUs in reach could install, and the installs asked of them.
    [[nodiscard]] RemoteInstalls& remoteInstalls() noexcept {
        return *remoteInstalls_;
    }

    /// The pairing this one hosts that waits for the player.
    [[nodiscard]] std::optional<HostPairing::Question> question() const {
        return pairing_.question(HostPairing::Clock::now());
    }
    /// The player's answer to the question about `guestId`. False with `error` when an accepted
    /// pairing could not be kept, which the guest is then told was declined.
    [[nodiscard]] bool answer(const std::string& guestId, bool accept, std::string& error);

    /// Starts pairing with the openSU announced as `peerId`. False with `refusal` when a
    /// pairing is under way or it is no longer announced.
    [[nodiscard]] bool pair(const std::string& peerId, std::string& refusal);
    /// The pairing this one asks for, while it is kept.
    [[nodiscard]] std::optional<GuestPairing::State> asking() const;
    /// Stops the pairing this one asks for and lets it go.
    void endAsking();

    /// What a host agreed to stream: where its stream takes packets, the session's keys, and
    /// whether this one joined a game that was running there already.
    struct PlayOffer {
        Endpoint stream;
        StreamKeys keys;
        bool joined{false};
        /// This one took over a seat of its profile.
        bool continued{false};
    };
    /// Asks the paired, announced openSU `hostId` to start its game `gameId` (its own id) as
    /// `profile`, this one's active profile, and stream it here, or to let this one join it while
    /// it runs there: then `waiting` is called and its answer is waited for, asked every second,
    /// for as long as its player may take. Blocks for the calls, so never on the loop. Nothing with
    /// `error` when it is gone, unpaired, refuses or its player declines; nothing without one when
    /// `stop` ended the call.
    [[nodiscard]] std::optional<PlayOffer>
    askToPlay(const std::stop_token& stop, const std::string& hostId,
              const wire::PlayChoice& choice, const std::string& profile,
              const std::function<void()>& waiting, std::string& error) const;

    /// Closes the paired, announced openSU `hostId`'s game `gameId` running there as
    /// `profile`, this one's active profile, which must play it there; how it stands is asked every
    /// second until it closed. Blocks, so never on the loop. False with `error` when it does not
    /// close; false without one when `stop` ended the call.
    [[nodiscard]] bool askToClose(const std::stop_token& stop, const std::string& hostId,
                                  const std::string& gameId, const std::string& profile,
                                  std::string& error) const;

    /// The asks to play a ROM together, this one's and the paired openSUs'.
    [[nodiscard]] NetplayAsks& netplay() const noexcept {
        return netplay_;
    }
    /// Asks the paired, announced `hostId` to play `ask`'s ROM together. Each of these blocks for
    /// the call, so never on the loop.
    [[nodiscard]] bool askNetplay(const std::stop_token& stop, const std::string& hostId,
                                  const wire::NetplayAsk& ask, std::string& error) const;
    /// How that ask stands.
    [[nodiscard]] std::optional<wire::NetplayVerdict> netplayStatus(const std::stop_token& stop,
                                                                    const std::string& hostId,
                                                                    const std::string& sha256,
                                                                    std::string& error) const;
    /// The save `peerId` handed over for the session on `sha256`.
    [[nodiscard]] std::optional<std::string> netplaySave(const std::stop_token& stop,
                                                         const std::string& peerId,
                                                         const std::string& sha256,
                                                         std::string& error) const;
    /// Where the announced `peerId` is.
    [[nodiscard]] std::optional<std::string> addressOf(const std::string& peerId,
                                                       std::string& error) const;
    /// A session's keys from the pairing with `peerId` and both salts.
    [[nodiscard]] std::optional<StreamKeys> netplayKeys(const std::string& peerId,
                                                        std::span<const std::uint8_t> guestSalt,
                                                        std::span<const std::uint8_t> hostSalt,
                                                        std::string& error) const;
    /// The game `id` runs here, played as `seats` say (an empty id, none runs): listed so, and the
    /// paired, announced openSUs are told to read the listing again.
    void playing(std::string id, wire::Seats seats);
    /// Invites the paired, announced openSU `peerId` to `game` running here. Blocks for the
    /// call, so never on the loop. False with `error` when it is gone or will not be asked.
    [[nodiscard]] bool invite(const std::stop_token& stop, const std::string& peerId,
                              const wire::Invitation& game, std::string& error) const;
    /// The same to the online game of a fan port running here.
    [[nodiscard]] bool invite(const std::stop_token& stop, const std::string& peerId,
                              const wire::PortInvitation& game, std::string& error) const;
    /// Tells every paired, announced openSU of this one's battery. Blocks for the calls, so never on
    /// the loop.
    void tellBattery(const std::stop_token& stop, const wire::BatteryNews& news) const;
    /// Passes a guest's ask to join the game here to the paired, announced openSU `peerId`
    /// the player plays it from, and sends the host `peerId` its player's answer to one. Block for
    /// the call, so never on the loop; false with `error` when it was not taken.
    [[nodiscard]] bool passJoinAsk(const std::stop_token& stop, const std::string& peerId,
                                   const wire::JoinAsk& ask, std::string& error) const;
    [[nodiscard]] bool answerJoinAsk(const std::stop_token& stop, const std::string& peerId,
                                     const wire::JoinAnswer& answer, std::string& error) const;
    /// Passes what a launch here asks to the paired, announced openSU `peerId` it is for, or
    /// answers host `peerId`'s; false with `error` when it was not taken.
    [[nodiscard]] bool passLaunchQuestion(const std::stop_token& stop, const std::string& peerId,
                                          const wire::LaunchQuestion& question,
                                          std::string& error) const;
    [[nodiscard]] bool answerLaunchQuestion(const std::stop_token& stop, const std::string& peerId,
                                            const wire::LaunchAnswer& answer,
                                            std::string& error) const;
    /// Tells the paired, announced openSU `peerId`, whose player plays the game here, that it asks
    /// for a file or no longer does; false with `error` when that was not taken.
    [[nodiscard]] bool passFileAsk(const std::stop_token& stop, const std::string& peerId,
                                   const wire::FileAsk& ask, std::string& error) const;
    /// A step of the player's on host `peerId`'s request: how the choice stands after it.
    [[nodiscard]] std::optional<wire::FileReply> stepFileRequest(const std::stop_token& stop,
                                                                 const std::string& peerId,
                                                                 const wire::FileStep& step,
                                                                 std::string& error) const;

    /// Sets what the paired `peerId` may do here (`PeerBook::allow`), and has it read that.
    [[nodiscard]] bool allow(const std::string& peerId, bool copy, std::string& error);
    /// Forgets `peerId` here, and tells it to forget this one when it is announced. False with
    /// `error` when it could not be forgotten here.
    [[nodiscard]] bool forget(const std::string& peerId, std::string& error);

  private:
    /// An unpairing to tell a peer of, off the loop.
    struct Notice {
        Endpoint endpoint;
        secrets::crypto::Bytes secret;
    };

    void wake();
    /// Has the worker tell the paired peers the listing changed.
    void tellNews();
    void work(const std::stop_token& stop);
    /// Every announced paired peer's games, their covers fetched as needed and those of peers no
    /// longer paired dropped; `complete` false when a peer's could not be listed or `stop` ended
    /// its call.
    [[nodiscard]] RemoteLibrary::Answers fetch(const std::stop_token& stop,
                                               const std::vector<Sighting>& online, bool& complete);
    /// The cover `token` of `host`, kept in `folder`.
    [[nodiscard]] std::filesystem::path coverOf(const Peer& host, const PeerClient& client,
                                                const secrets::crypto::Bytes& secret,
                                                const std::string& token,
                                                const std::filesystem::path& folder) const;
    /// The cover `token` of the paired, announced `hostId`, kept in `folder`; empty when it cannot
    /// be had.
    [[nodiscard]] std::filesystem::path coverFrom(const std::stop_token& stop,
                                                  const std::string& hostId,
                                                  const std::string& token,
                                                  const std::filesystem::path& folder) const;
    /// Where the thumbnails `hostId` offers are kept, apart from its listed covers.
    [[nodiscard]] std::filesystem::path offeredFolder(const std::string& hostId) const;
    void tell(const std::stop_token& stop, const Notice& notice) const;
    /// Where the paired, announced `hostId` listens and the pairing's secret; nothing with why.
    [[nodiscard]] std::optional<RomImport::Link> linkTo(const std::string& hostId,
                                                        std::string& why) const;
    /// `method` `route` with `body` asked of `hostId`: its answer, whatever its status, at most
    /// `largest` bytes; nothing with `error` when it was not reached.
    [[nodiscard]] std::optional<net::WebClient::Answer>
    callHost(const std::stop_token& stop, const std::string& hostId, std::string_view method,
             std::string_view route, const std::string& body, std::size_t largest,
             std::string& error) const;
    /// `method` `route` with `body` asked of `hostId`: the answer's body when it says OK, at most
    /// `largest` bytes; nothing with `error` otherwise.
    [[nodiscard]] std::optional<std::string>
    askHost(const std::stop_token& stop, const std::string& hostId, std::string_view method,
            std::string_view route, const std::string& body, std::size_t largest,
            std::string& error) const;

    /// One openSU per profile on the LAN: one without it neither announces, listens nor syncs.
    fileio::InstanceLock homeLock_;
    net::WebClient web_;
    std::filesystem::path coverCache_;
    std::shared_ptr<RemoteLibrary> remote_;
    std::function<void()> changed_;
    PeerBook book_;
    std::string name_;
    HostPairing pairing_{book_.id()};
    SharedLibrary library_;
    /// The paired peers are to be told the listing changed.
    bool newsDue_{false};
    save_sync::SaveSync& saves_;
    profiles::ProfileBook& profiles_;
    ProfileCopies copies_{profiles_};
    LoginCopies logins_;
    /// Mutable: a worker holding a const node hands saves over through it; it locks itself.
    mutable NetplayAsks netplay_;
    RomShelf shelf_;
    CoverDesk covers_;
    InstallShelf installable_;
    InstallDesk installDesk_;
    LanListener listener_;
    std::string problem_;
    std::unique_ptr<ServiceDiscovery> discovery_;
    /// Stopped first, so no import asks for a link while the node goes.
    std::unique_ptr<RomImport> imports_;
    /// Stopped once the worker, which tells it who is in reach, is.
    std::unique_ptr<RemoteInstalls> remoteInstalls_;
    /// Loop only.
    std::unique_ptr<GuestPairing> asking_;
    std::mutex mutex_;
    std::condition_variable_any wake_;
    bool woken_{false};
    std::vector<Notice> notices_;
    /// Last, so it stops before what it uses goes.
    std::jthread worker_;
};

} // namespace opensu::lan
