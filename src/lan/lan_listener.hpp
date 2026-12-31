// lan_listener — this openSU's listener on the LAN (`lucent::http::Server` on every IPv4
// interface, never the loopback control port). Open to anyone: `GET /lan/hello` (the id and name,
// all an unpaired openSU learns) and the three pairing calls. Everything else is for paired
// peers only, signed, its body and answer sealed (`request_signature`): `GET /lan/library` (the
// shared listing), `GET /lan/cover/<token>` (one shared cover), `POST /lan/unpair` (the peer
// forgets this one, and this one it), the profiles (`GET /lan/profiles`, a copy asked of the player
// through `ProfileCopies`: `POST /lan/profiles/copy`, `/copy/status`, and `/unlink`), a store
// sign-in of this openSU's asked of the player through `LoginCopies` (`POST /lan/login`,
// `/status`), the save routes of a profile linked with the peer (`save_sync::SaveSync`:
// `/lan/saves/status`, `/get`,
// `/news`,
// `/synced`), `POST /lan/play`, which asks to play a listed game here over remote play or to join
// it while it runs here (`play`), and how such an ask stands (`/lan/play/status`), and ROM import's
// routes (`RomShelf`: `GET /lan/roms`, `POST /lan/roms/file`, `/chunk`), and the frame generation
// shaders of the player's Lossless.dll (`GET /lan/framegen/modules`), and installing a store game
// here (`InstallShelf`, `InstallDesk`: `GET /lan/installs`, `POST /lan/install`, `/status`,
// `/cancel`, `/licence`). A request
// that fails its signature, comes late, repeats or does not open is refused with 403, as are the
// save routes of a profile not linked with the peer and the ROM and install file routes from a peer
// not let copy (`Peer::copy`).
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "cover_desk.hpp"
#include "host_pairing.hpp"
#include "install_desk.hpp"
#include "install_shelf.hpp"
#include "login_copies.hpp"
#include "lucent/http.h"
#include "netplay_asks.hpp"
#include "pairing_keys.hpp"
#include "peer_book.hpp"
#include "profile_copies.hpp"
#include "profiles/profile_book.hpp"
#include "request_signature.hpp"
#include "rom_shelf.hpp"
#include "save_sync/save_sync.hpp"
#include "shared_library.hpp"
#include "wire.hpp"

namespace opensu::lan {

/// What this openSU says to a peer's request to play a game here.
struct PlayOutcome {
    /// The UDP port the peer's stream takes packets on; nothing while waiting or refused.
    std::optional<std::uint16_t> port;
    /// The player here is asked to let the peer join the game that runs here.
    bool waiting{false};
    /// The game was running here already, and goes on when the peer leaves.
    bool joined{false};
    /// The peer took over a seat of its profile.
    bool continued{false};
    /// Why it will not, when it will not.
    std::string refusal;
};

class LanListener {
  public:
    struct Sources {
        PeerBook& book;
        HostPairing& pairing;
        const SharedLibrary& library;
        save_sync::SaveSync& saves;
        /// The profiles here: the save routes answer only for one linked with the caller.
        profiles::ProfileBook& profiles;
        /// The copies of them asked for, each put to the player.
        ProfileCopies& copies;
        /// The asks for this openSU's store sign-ins, each put to the player.
        LoginCopies& logins;
        /// The asks to play a ROM together, and the saves handed over for one.
        NetplayAsks& netplay;
        RomShelf& roms;
        /// The asks about a listed game's cover and match.
        CoverDesk& covers;
        /// The store games that could be installed here, and the installs peers ask for.
        InstallShelf& installable;
        InstallDesk& installs;
        /// The name this openSU goes by now.
        std::function<std::string()> name;
        /// A guest collected its accepted pairing and is kept; called on the listener's thread.
        std::function<void(const Peer&)> paired;
        /// A peer unpaired itself; called on the listener's thread.
        std::function<void(const Peer&)> unpaired;
        /// A peer asks to play `choice`, a game this one lists launched one of the ways it lists,
        /// here as `profile`: the one the peer asked for when it is linked with the peer
        /// (`linked`), else the first; `keys` seal that session. Called on the listener's thread.
        std::function<PlayOutcome(const Peer& peer, const wire::PlayChoice& choice,
                                  const std::string& profile, bool linked, const StreamKeys& keys)>
            play;
        /// How the peer's waiting ask to join `game` stands; nothing when it has none. Called on
        /// the listener's thread.
        std::function<std::optional<wire::PlayVerdict>(const Peer& peer, const std::string& game)>
            playStatus;
        /// A peer whose profile linked with it plays `game` here closes it; how that stands. Any
        /// other is refused before this is called. Called on the listener's thread.
        std::function<wire::PlayVerdict(const Peer& peer, const std::string& game)> close;
        /// A peer invites this one to its game running now; why it will not be asked, or nothing.
        /// Called on the listener's thread.
        std::function<std::optional<std::string>(const Peer& peer,
                                                 const wire::Invitation& invitation)>
            invited;
        /// A peer invites this one to a fan port's own online game there. Called on the listener's
        /// thread.
        std::function<void(const Peer& peer, const wire::PortInvitation& invitation)> portInvited;
        /// The host a game here streams from passes another guest's ask to join it, for the player
        /// here, who plays it there; why it will not be asked, or nothing. Called on the
        /// listener's thread.
        std::function<std::optional<std::string>(const Peer& peer, const wire::JoinAsk& ask)>
            joinAsked;
        /// The openSU the player here plays from answers an ask passed to it; why it was not
        /// taken, or nothing. Called on the listener's thread.
        std::function<std::optional<std::string>(const Peer& peer, const wire::JoinAnswer& answer)>
            joinAnswered;
        /// The host a game here streams from passes what its launch asks, for the player here; why
        /// it will not be asked, or nothing. Called on the listener's thread.
        std::function<std::optional<std::string>(const Peer& peer,
                                                 const wire::LaunchQuestion& question)>
            launchAsked;
        /// The openSU a game here was started for answers a question passed to it; why it was not
        /// taken, or nothing. Called on the listener's thread.
        std::function<std::optional<std::string>(const Peer& peer,
                                                 const wire::LaunchAnswer& answer)>
            launchAnswered;
        /// The game played here from host `peer` asks its player for a file, or no longer does; why
        /// the player will not be asked, or nothing. Called on the listener's thread.
        std::function<std::optional<std::string>(const Peer& peer, const wire::FileAsk& ask)>
            fileAsked;
        /// A step of `peer`'s player on a request passed to it: how the choice stands after it, or
        /// nothing with `why` when none waits for it. Called on the listener's thread.
        std::function<std::optional<wire::FileReply>(const Peer& peer, const wire::FileStep& step,
                                                     std::string& why)>
            fileStepped;
        /// A peer's listing changed; called on the listener's thread.
        std::function<void()> libraryNews;
        /// A peer's battery runs low, or drains on its charger. Called on the listener's thread.
        std::function<void(const Peer& peer, const wire::BatteryNews& news)> batteryLow;
        /// The frame generation shaders for a peer, or nothing with why; called on the listener's
        /// thread. Empty answers that this openSU has none.
        std::function<std::optional<std::string>(std::string& why)> frameGenModules;
        /// A request came, before it is routed; called on the listener's thread. Empty does
        /// nothing.
        std::function<void()> heard;
    };

    /// Listens on `port`, or a free one when it is 0, once started.
    LanListener(Sources sources, std::uint16_t port);
    ~LanListener();
    LanListener(const LanListener&) = delete;
    LanListener& operator=(const LanListener&) = delete;
    LanListener(LanListener&&) = delete;
    LanListener& operator=(LanListener&&) = delete;

    /// Binds; false when the port cannot be had.
    [[nodiscard]] bool start();
    /// Stops listening and waits for the requests under way.
    void stop();
    [[nodiscard]] std::uint16_t port() const noexcept;

    /// Routes a request; exposed so the routes are testable without a socket.
    [[nodiscard]] lucent::http::Response handle(const lucent::http::Request& request);

  private:
    /// A request that passed its signature: from whom, with what secret, and what its seals are
    /// keyed by.
    struct Signed {
        Peer peer;
        secrets::crypto::Bytes secret;
        std::string nonce;
        std::int64_t time{0};
    };

    [[nodiscard]] lucent::http::Response pair(const lucent::http::Request& request);
    [[nodiscard]] lucent::http::Response reveal(const lucent::http::Request& request);
    [[nodiscard]] lucent::http::Response pairStatus(const lucent::http::Request& request);
    /// The signed routes, once `verified` holds.
    [[nodiscard]] lucent::http::Response peerRoute(const lucent::http::Request& request,
                                                   const Signed& verified);
    /// The save routes, `body` opened.
    [[nodiscard]] lucent::http::Response savesRoute(std::string_view path, std::string_view body,
                                                    const Signed& verified);
    /// `/lan/roms/file` and `/chunk`, `body` opened.
    [[nodiscard]] lucent::http::Response romsRoute(std::string_view path, std::string_view body,
                                                   const Signed& verified);
    /// `/lan/roms/install`, `body` opened: a listed install's files.
    [[nodiscard]] lucent::http::Response installFilesRoute(std::string_view body,
                                                           const Signed& verified);
    /// `/lan/profiles/copy`, `/copy/status` and `/unlink`, `body` opened.
    [[nodiscard]] lucent::http::Response profilesRoute(std::string_view path, std::string_view body,
                                                       const Signed& verified);
    /// `/lan/login` and `/status`.
    [[nodiscard]] lucent::http::Response loginRoute(std::string_view path, std::string_view body,
                                                    const Signed& verified);
    /// `/lan/netplay`, `/status` and `/save`, `body` opened.
    [[nodiscard]] lucent::http::Response netplayRoute(std::string_view path, std::string_view body,
                                                      const Signed& verified);
    /// `/lan/play`, `body` opened.
    [[nodiscard]] lucent::http::Response playRoute(std::string_view body, const Signed& verified);
    /// `/lan/play/status`, `body` opened.
    [[nodiscard]] lucent::http::Response closeRoute(std::string_view body, const Signed& verified);
    /// `/lan/install` and what follows it (`install_wire`), `body` opened; empty for the listing.
    [[nodiscard]] lucent::http::Response installRoute(std::string_view path, std::string_view body,
                                                      const Signed& verified);
    [[nodiscard]] lucent::http::Response playStatusRoute(std::string_view body,
                                                         const Signed& verified);
    /// `/lan/invite`, `body` opened.
    [[nodiscard]] lucent::http::Response inviteRoute(std::string_view body, const Signed& verified);
    [[nodiscard]] lucent::http::Response portInviteRoute(std::string_view body,
                                                         const Signed& verified);
    /// `/lan/play/question` and `/lan/play/answer`, `body` opened.
    [[nodiscard]] lucent::http::Response launchRoute(std::string_view path, std::string_view body,
                                                     const Signed& verified);
    [[nodiscard]] lucent::http::Response fileRoute(std::string_view path, std::string_view body,
                                                   const Signed& verified);
    /// `/lan/join/ask` and `/lan/join/answer`, `body` opened.
    [[nodiscard]] lucent::http::Response joinRoute(std::string_view path, std::string_view body,
                                                   const Signed& verified);
    [[nodiscard]] lucent::http::Response coversRoute(std::string_view path, std::string_view body);
    [[nodiscard]] std::optional<Signed> verify(const lucent::http::Request& request);

    Sources sources_;
    ReplayGuard replay_;
    /// Last, so its threads stop before what they read goes.
    lucent::http::Server server_;
};

} // namespace opensu::lan
