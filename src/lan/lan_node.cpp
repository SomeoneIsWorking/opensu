#include "lan_node.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <iterator>
#include <set>
#include <system_error>
#include <thread>
#include <utility>

#include "fileio/atomic_write.hpp"
#include "lucent/log.h"
#include "lucent/text.h"
#include "pairing_keys.hpp"
#include "peer_ask.hpp"
#include "peer_save_target.hpp"
#include "secrets/secret.hpp"

namespace opensu::lan {
namespace {

namespace fs = std::filesystem;

constexpr long ok = 200;
constexpr std::size_t largestListing = std::size_t{8} * 1024 * 1024;
constexpr std::size_t largestCover = std::size_t{16} * 1024 * 1024;
constexpr std::size_t largestNotice = std::size_t{16} * 1024;
/// How often a guest waiting to join asks how its ask stands, and how long it waits for the host's
/// player, a little past the host's own patience.
constexpr std::chrono::seconds playPoll{1};
constexpr std::chrono::seconds playPatience{130};
/// How long a copy of a sign-in is polled for, a little past the host's `askPatience`.
constexpr std::chrono::seconds loginPatience{askPatience + std::chrono::seconds{10}};
constexpr std::size_t largestSave = std::size_t{4} * 1024 * 1024;
/// The LSFG 3 shaders of a Lossless.dll, a few megabytes.
constexpr std::size_t largestShaders = std::size_t{32} * 1024 * 1024;
/// How often the worker looks at who is announced.
constexpr std::chrono::seconds lookEvery{2};
/// How often the paired peers' games are asked for again while nothing changes.
constexpr std::chrono::seconds refetchEvery{60};
constexpr std::array<std::string_view, 3> coverExtensions{".png", ".jpg", ".webp"};

/// The shared saves' group of targets the paired peers make.
constexpr std::string_view savesGroup = "lan";

std::string_view extensionOf(std::string_view contentType) {
    if (contentType.starts_with("image/png")) {
        return ".png";
    }
    if (contentType.starts_with("image/webp")) {
        return ".webp";
    }
    return ".jpg";
}

/// The body of a host's answer; nothing with why when the host refused.
std::optional<std::string> accepted(net::WebClient::Answer answer, std::string& error) {
    if (answer.status != ok) {
        const std::string why{lucent::text::trim(answer.body)};
        error = why.empty() ? "HTTP " + std::to_string(answer.status) : why;
        return std::nullopt;
    }
    return std::move(answer.body);
}

} // namespace

LanNode::LanNode(Setup setup)
    : homeLock_{setup.lockFile}, coverCache_{std::move(setup.coverCache)},
      remote_{std::move(setup.remote)}, changed_{std::move(setup.changed)},
      book_{std::move(setup.bookFile), std::move(setup.secrets)}, name_{std::move(setup.name)},
      saves_{setup.saves}, profiles_{setup.profiles}, logins_{std::move(setup.logins)},
      listener_{LanListener::Sources{.book = book_,
                                     .pairing = pairing_,
                                     .library = library_,
                                     .saves = saves_,
                                     .profiles = profiles_,
                                     .copies = copies_,
                                     .logins = logins_,
                                     .netplay = netplay_,
                                     .roms = shelf_,
                                     .covers = covers_,
                                     .installable = installable_,
                                     .installs = installDesk_,
                                     .name =
                                         [this] {
                                             return name_;
                                         },
                                     .paired =
                                         [this](const Peer& /*peer*/) {
                                             wake();
                                         },
                                     .unpaired =
                                         [this](const Peer& /*peer*/) {
                                             wake();
                                         },
                                     .play = std::move(setup.play),
                                     .playStatus = std::move(setup.playStatus),
                                     .close = std::move(setup.close),
                                     .invited = std::move(setup.invited),
                                     .portInvited = std::move(setup.portInvited),
                                     .joinAsked = std::move(setup.joinAsked),
                                     .joinAnswered = std::move(setup.joinAnswered),
                                     .launchAsked = std::move(setup.launchAsked),
                                     .launchAnswered = std::move(setup.launchAnswered),
                                     .fileAsked = std::move(setup.fileAsked),
                                     .fileStepped = std::move(setup.fileStepped),
                                     .libraryNews =
                                         [this] {
                                             wake();
                                         },
                                     .batteryLow = std::move(setup.batteryLow),
                                     .frameGenModules = std::move(setup.frameGenModules),
                                     .heard = std::move(setup.heard)},
                setup.port} {
    if (!homeLock_.held()) {
        problem_ = "another " OPENSU_DISPLAY_NAME " with this profile is on the LAN";
        lucent::warn("lan", "not joining the LAN: {}", problem_);
    } else if (!listener_.start()) {
        problem_ = setup.port == 0 ? std::string{"no port can be had to listen on"}
                                   : "port " + std::to_string(setup.port) + " is taken";
        lucent::warn("lan", "the LAN listener cannot start: {}", problem_);
    } else {
        lucent::info("lan",
                     "listening for other " OPENSU_DISPLAY_NAME "s"
                     " on port {}",
                     listener_.port());
        std::string error;
        discovery_ = setup.discovery(Announcement{book_.id(), name_, listener_.port()}, error);
        if (!discovery_) {
            problem_ = error;
            lucent::warn("lan", "this " OPENSU_DISPLAY_NAME " cannot be found on the LAN: {}",
                         problem_);
        }
    }
    RomImport::Setup roms = std::move(setup.roms);
    roms.selfId = book_.id();
    roms.link = [this](const std::string& host, std::string& why) {
        return linkTo(host, why);
    };
    imports_ = std::make_unique<RomImport>(std::move(roms), web_);
    remoteInstalls_ = std::make_unique<RemoteInstalls>(RemoteInstalls::Setup{
        .ask =
            [this](const std::stop_token& stop, const std::string& hostId, std::string_view method,
                   std::string_view route, const std::string& body, std::string& error) {
                return askHost(stop, hostId, method, route, body, largestListing, error);
            },
        .cover =
            [this](const std::stop_token& stop, const std::string& hostId, const std::string& token,
                   const fs::path& folder) {
                return coverFrom(stop, hostId, token, folder);
            },
        .covers = coverCache_});
    if (!homeLock_.held()) {
        return;
    }
    saves_.setTargets(savesGroup, [this] {
        std::vector<std::shared_ptr<save_sync::SaveTarget>> targets;
        for (Peer& peer : book_.paired()) {
            targets.push_back(
                std::make_shared<PeerSaveTarget>(std::move(peer), book_, profiles_, web_, [this] {
                    return sightings();
                }));
        }
        return targets;
    });
    worker_ = std::jthread{[this](const std::stop_token& stop) {
        work(stop);
    }};
}

LanNode::~LanNode() {
    saves_.setTargets(savesGroup, {});
    imports_.reset();
    worker_.request_stop();
    wake_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
    remoteInstalls_.reset();
    asking_.reset();
    discovery_.reset();
    listener_.stop();
}

LanNode::Status LanNode::status() const {
    return Status{.name = discovery_ ? discovery_->announcedName() : name_,
                  .port = listener_.port(),
                  .problem = problem_};
}

std::vector<Sighting> LanNode::sightings() const {
    return discovery_ ? discovery_->sightings() : std::vector<Sighting>{};
}

bool LanNode::answer(const std::string& guestId, bool accept, std::string& error) {
    if (!pairing_.decide(guestId, accept ? Verdict::Accepted : Verdict::Declined,
                         HostPairing::Clock::now()) &&
        accept) {
        error = "the pairing lapsed; ask again from the other " OPENSU_DISPLAY_NAME;
        return false;
    }
    return true;
}

bool LanNode::pair(const std::string& peerId, std::string& refusal) {
    if (asking_ && !asking_->done()) {
        refusal = "already pairing with " + asking_->host().name;
        return false;
    }
    const std::vector<Sighting> seen = sightings();
    const auto host = std::ranges::find(seen, peerId, &Sighting::id);
    if (host == seen.end()) {
        refusal = "that " OPENSU_DISPLAY_NAME " is no longer on the LAN";
        return false;
    }
    asking_ = std::make_unique<GuestPairing>(web_, book_, Peer{book_.id(), name_}, *host);
    return true;
}

std::optional<GuestPairing::State> LanNode::asking() const {
    if (!asking_) {
        return std::nullopt;
    }
    return asking_->state();
}

void LanNode::endAsking() {
    asking_.reset();
    wake();
}

bool LanNode::askToClose(const std::stop_token& stop, const std::string& hostId,
                         const std::string& gameId, const std::string& profile,
                         std::string& error) const {
    const std::string request = wire::write(wire::CloseRequest{gameId, profile});
    const auto until = std::chrono::steady_clock::now() + playPatience;
    while (!stop.stop_requested() && std::chrono::steady_clock::now() < until) {
        const std::optional<std::string> body =
            askHost(stop, hostId, "POST", wire::closeRoute, request, largestNotice, error);
        const std::optional<wire::PlayVerdict> verdict =
            body ? wire::readPlayVerdict(*body) : std::nullopt;
        if (!verdict) {
            if (body) {
                error = "its answer is not a verdict";
            }
            return false;
        }
        if (verdict->verdict == "closed") {
            return true;
        }
        if (verdict->verdict != "waiting") {
            error = verdict->why.empty() ? "it did not close" : verdict->why;
            return false;
        }
        std::this_thread::sleep_for(playPoll);
    }
    if (!stop.stop_requested()) {
        error = "it did not close in time";
    }
    return false;
}

std::optional<LanNode::PlayOffer>
LanNode::askToPlay(const std::stop_token& stop, const std::string& hostId,
                   const wire::PlayChoice& choice, const std::string& profile,
                   const std::function<void()>& waiting, std::string& error) const {
    const std::vector<Sighting> seen = sightings();
    const auto host = std::ranges::find(seen, hostId, &Sighting::id);
    std::optional<secrets::crypto::Bytes> secret = book_.secretOf(hostId);
    if (host == seen.end() || !secret) {
        error = host == seen.end() ? "that " OPENSU_DISPLAY_NAME " is not on the LAN now"
                                   : "that " OPENSU_DISPLAY_NAME " is not paired with this one";
        return std::nullopt;
    }
    const secrets::crypto::Bytes salt = secrets::crypto::randomBytes(secrets::crypto::nonceBytes);
    const PeerClient client{web_, Endpoint{host->address, host->port}, stop};
    const net::Result<net::WebClient::Answer> answer =
        client.call("POST", wire::playRoute,
                    wire::write(wire::PlayRequest{choice.game, choice.option, profile, salt,
                                                  choice.screenWidth, choice.screenHeight,
                                                  choice.join, choice.takeOver, choice.motion}),
                    PeerClient::Signer{book_.id(), *secret}, largestNotice);
    std::optional<wire::PlayAnswer> offered;
    if (!answer) {
        error = answer.error();
    } else if (answer->status == ok) {
        offered = wire::readPlayAnswer(answer->body);
        if (!offered) {
            error = "its answer is not an offer to stream";
        }
    } else {
        error = answer->body.empty() ? "HTTP " + std::to_string(answer->status) : answer->body;
        while (!error.empty() && error.back() == '\n') {
            error.pop_back();
        }
    }
    if (offered && offered->waiting) {
        waiting();
        const auto until = std::chrono::steady_clock::now() + playPatience;
        while (!stop.stop_requested() && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(playPoll);
            const std::optional<std::string> body =
                askHost(stop, hostId, "POST", wire::playStatusRoute,
                        wire::write(wire::GameRef{choice.game}), largestNotice, error);
            const std::optional<wire::PlayVerdict> verdict =
                body ? wire::readPlayVerdict(*body) : std::nullopt;
            if (!verdict) {
                if (body) {
                    error = "its answer is not a verdict";
                }
                break;
            }
            if (verdict->verdict == "accepted") {
                offered->port = verdict->port;
                break;
            }
            if (verdict->verdict == "declined") {
                error = verdict->why.empty() ? "its player declined" : verdict->why;
                break;
            }
        }
        if (offered->port == 0 && error.empty() && !stop.stop_requested()) {
            error = "its player did not answer";
        }
    }
    std::optional<PlayOffer> offer;
    if (offered && offered->port != 0) {
        offer = PlayOffer{.stream = Endpoint{host->address, offered->port},
                          .keys = streamKeys(*secret, salt, offered->salt),
                          .joined = offered->joined,
                          .continued = offered->continued};
    }
    secrets::wipeBytes(secret->data(), secret->size());
    return offer;
}

bool LanNode::askNetplay(const std::stop_token& stop, const std::string& hostId,
                         const wire::NetplayAsk& ask, std::string& error) const {
    return askHost(stop, hostId, "POST", wire::netplayRoute, wire::write(ask), largestNotice, error)
        .has_value();
}

std::optional<wire::NetplayVerdict> LanNode::netplayStatus(const std::stop_token& stop,
                                                           const std::string& hostId,
                                                           const std::string& sha256,
                                                           std::string& error) const {
    const std::optional<std::string> body =
        askHost(stop, hostId, "POST", wire::netplayStatusRoute,
                wire::write(wire::NetplayRom{sha256}), largestNotice, error);
    if (!body) {
        return std::nullopt;
    }
    std::optional<wire::NetplayVerdict> verdict = wire::readNetplayVerdict(*body);
    if (!verdict) {
        error = "its answer is not a verdict";
    }
    return verdict;
}

std::optional<std::string> LanNode::netplaySave(const std::stop_token& stop,
                                                const std::string& peerId,
                                                const std::string& sha256,
                                                std::string& error) const {
    return askHost(stop, peerId, "POST", wire::netplaySaveRoute,
                   wire::write(wire::NetplayRom{sha256}), largestSave, error);
}

std::optional<std::string> LanNode::addressOf(const std::string& peerId, std::string& error) const {
    const std::vector<Sighting> seen = sightings();
    const auto peer = std::ranges::find(seen, peerId, &Sighting::id);
    if (peer == seen.end()) {
        error = "that " OPENSU_DISPLAY_NAME " is not on the LAN now";
        return std::nullopt;
    }
    return peer->address;
}

std::optional<StreamKeys> LanNode::netplayKeys(const std::string& peerId,
                                               std::span<const std::uint8_t> guestSalt,
                                               std::span<const std::uint8_t> hostSalt,
                                               std::string& error) const {
    std::optional<secrets::crypto::Bytes> secret = book_.secretOf(peerId);
    if (!secret) {
        error = "that " OPENSU_DISPLAY_NAME " is not paired with this one";
        return std::nullopt;
    }
    StreamKeys keys = streamKeys(*secret, guestSalt, hostSalt);
    secrets::wipeBytes(secret->data(), secret->size());
    return keys;
}

std::optional<RomImport::Link> LanNode::linkTo(const std::string& hostId, std::string& why) const {
    const std::vector<Sighting> seen = sightings();
    const auto host = std::ranges::find(seen, hostId, &Sighting::id);
    std::optional<secrets::crypto::Bytes> secret = book_.secretOf(hostId);
    if (host == seen.end() || !secret) {
        if (secret) {
            secrets::wipeBytes(secret->data(), secret->size());
        }
        why = host == seen.end() ? "that " OPENSU_DISPLAY_NAME " is not on the LAN now"
                                 : "that " OPENSU_DISPLAY_NAME " is not paired with this one";
        return std::nullopt;
    }
    return RomImport::Link{Endpoint{host->address, host->port}, std::move(*secret)};
}

void LanNode::playing(std::string id, wire::Seats seats) {
    library_.playing(std::move(id), std::move(seats));
    tellNews();
}

void LanNode::tellNews() {
    {
        const std::lock_guard lock{mutex_};
        newsDue_ = true;
    }
    wake();
}

bool LanNode::allow(const std::string& peerId, bool copy, std::string& error) {
    if (!book_.allow(peerId, copy, error)) {
        return false;
    }
    tellNews();
    return true;
}

void LanNode::shareInstallable(const std::vector<library::Game>& games) {
    if (installable_.share(games)) {
        tellNews();
    }
}

void LanNode::share(const std::vector<library::Game>& games, std::string hosting,
                    const std::vector<std::string>& home) {
    const wire::Listing before = library_.listing();
    library_.share(games, std::move(hosting), home);
    if (library_.listing() != before) {
        tellNews();
    }
}

std::optional<wire::CoverOffersAnswer> LanNode::coverOffers(const std::stop_token& stop,
                                                            const std::string& hostId,
                                                            const wire::CoverAsk& ask,
                                                            std::string& error) const {
    if (ask.fresh) {
        std::error_code ec;
        fs::remove_all(offeredFolder(hostId), ec);
    }
    const std::optional<std::string> body = askHost(stop, hostId, "POST", wire::coverOffersRoute,
                                                    wire::write(ask), largestNotice, error);
    if (!body) {
        return std::nullopt;
    }
    std::optional<wire::CoverOffersAnswer> answer = wire::readCoverOffers(*body);
    if (!answer) {
        error = "the host's answer cannot be read";
    }
    return answer;
}

fs::path LanNode::offeredFolder(const std::string& hostId) const {
    return coverCache_ / hostId / "offered";
}

bool LanNode::pickCover(const std::stop_token& stop, const std::string& hostId,
                        const wire::CoverPick& pick, std::string& error) const {
    return askHost(stop, hostId, "POST", wire::coverPickRoute, wire::write(pick), largestNotice,
                   error)
        .has_value();
}

bool LanNode::matchGame(const std::stop_token& stop, const std::string& hostId,
                        const wire::GameMatch& match, std::string& error) const {
    return askHost(stop, hostId, "POST", wire::gameMatchRoute, wire::write(match), largestNotice,
                   error)
        .has_value();
}

fs::path LanNode::offeredCover(const std::stop_token& stop, const std::string& hostId,
                               const std::string& token) const {
    return coverFrom(stop, hostId, token, offeredFolder(hostId));
}

fs::path LanNode::coverFrom(const std::stop_token& stop, const std::string& hostId,
                            const std::string& token, const fs::path& folder) const {
    std::string why;
    std::optional<RomImport::Link> link = linkTo(hostId, why);
    const std::optional<Peer> host = book_.find(hostId);
    if (!link || !host) {
        lucent::warn("lan", "a cover cannot be asked for: {}", why);
        return {};
    }
    const PeerClient client{web_, link->endpoint, stop};
    fs::path file = coverOf(*host, client, link->secret, token, folder);
    secrets::wipeBytes(link->secret.data(), link->secret.size());
    return file;
}

void LanNode::tellBattery(const std::stop_token& stop, const wire::BatteryNews& news) const {
    for (const Sighting& sighting : sightings()) {
        std::string error;
        if (book_.find(sighting.id) && !askHost(stop, sighting.id, "POST", wire::batteryRoute,
                                                wire::write(news), largestNotice, error)) {
            lucent::info("lan", "{} was not told of the battery: {}", sighting.name, error);
        }
    }
}

bool LanNode::invite(const std::stop_token& stop, const std::string& peerId,
                     const wire::Invitation& game, std::string& error) const {
    return askHost(stop, peerId, "POST", wire::inviteRoute, wire::write(game), largestNotice, error)
        .has_value();
}

bool LanNode::invite(const std::stop_token& stop, const std::string& peerId,
                     const wire::PortInvitation& game, std::string& error) const {
    return askHost(stop, peerId, "POST", wire::portInviteRoute, wire::write(game), largestNotice,
                   error)
        .has_value();
}

bool LanNode::passJoinAsk(const std::stop_token& stop, const std::string& peerId,
                          const wire::JoinAsk& ask, std::string& error) const {
    return askHost(stop, peerId, "POST", wire::joinAskRoute, wire::write(ask), largestNotice, error)
        .has_value();
}

bool LanNode::answerJoinAsk(const std::stop_token& stop, const std::string& peerId,
                            const wire::JoinAnswer& answer, std::string& error) const {
    return askHost(stop, peerId, "POST", wire::joinAnswerRoute, wire::write(answer), largestNotice,
                   error)
        .has_value();
}

bool LanNode::passLaunchQuestion(const std::stop_token& stop, const std::string& peerId,
                                 const wire::LaunchQuestion& question, std::string& error) const {
    return askHost(stop, peerId, "POST", wire::launchQuestionRoute, wire::write(question),
                   largestNotice, error)
        .has_value();
}

bool LanNode::answerLaunchQuestion(const std::stop_token& stop, const std::string& peerId,
                                   const wire::LaunchAnswer& answer, std::string& error) const {
    return askHost(stop, peerId, "POST", wire::launchAnswerRoute, wire::write(answer),
                   largestNotice, error)
        .has_value();
}

bool LanNode::passFileAsk(const std::stop_token& stop, const std::string& peerId,
                          const wire::FileAsk& ask, std::string& error) const {
    return askHost(stop, peerId, "POST", wire::fileAskRoute, wire::write(ask), largestNotice, error)
        .has_value();
}

std::optional<wire::FileReply> LanNode::stepFileRequest(const std::stop_token& stop,
                                                        const std::string& peerId,
                                                        const wire::FileStep& step,
                                                        std::string& error) const {
    const std::optional<std::string> body = askHost(stop, peerId, "POST", wire::fileStepRoute,
                                                    wire::write(step), largestListing, error);
    if (!body) {
        return std::nullopt;
    }
    std::optional<wire::FileReply> reply = wire::readFileReply(*body);
    if (!reply) {
        error = "its answer is not a file chooser";
    }
    return reply;
}

std::optional<net::WebClient::Answer>
LanNode::callHost(const std::stop_token& stop, const std::string& hostId, std::string_view method,
                  std::string_view route, const std::string& body, std::size_t largest,
                  std::string& error) const {
    std::optional<RomImport::Link> link = linkTo(hostId, error);
    if (!link) {
        return std::nullopt;
    }
    const PeerClient client{web_, link->endpoint, stop};
    net::Result<net::WebClient::Answer> answer =
        client.call(method, route, body, PeerClient::Signer{book_.id(), link->secret}, largest);
    secrets::wipeBytes(link->secret.data(), link->secret.size());
    if (!answer) {
        error = answer.error();
        return std::nullopt;
    }
    return std::move(*answer);
}

std::optional<std::string> LanNode::askHost(const std::stop_token& stop, const std::string& hostId,
                                            std::string_view method, std::string_view route,
                                            const std::string& body, std::size_t largest,
                                            std::string& error) const {
    std::optional<net::WebClient::Answer> answer =
        callHost(stop, hostId, method, route, body, largest, error);
    return answer ? accepted(std::move(*answer), error) : std::nullopt;
}

std::optional<wire::Shelf> LanNode::romsOf(const std::stop_token& stop, const std::string& hostId,
                                           std::string& error) const {
    const std::optional<std::string> body =
        askHost(stop, hostId, "GET", wire::romListRoute, {}, largestListing, error);
    if (!body) {
        return std::nullopt;
    }
    std::optional<wire::Shelf> shelf = wire::readShelf(*body);
    if (!shelf) {
        error = "its answer is not a ROM listing";
    }
    return shelf;
}

std::optional<std::vector<wire::InstallCopy>> LanNode::installsOf(const std::stop_token& stop,
                                                                  const std::string& hostId,
                                                                  std::string& error) const {
    const std::optional<std::string> body =
        askHost(stop, hostId, "GET", wire::installedRoute, {}, largestListing, error);
    if (!body) {
        return std::nullopt;
    }
    std::optional<wire::Shelf> shelf = wire::readShelf(*body);
    if (!shelf) {
        error = "its answer is not a list of installs";
        return std::nullopt;
    }
    return std::move(shelf->installs);
}

std::optional<std::vector<wire::RomFile>> LanNode::installFilesOf(const std::stop_token& stop,
                                                                  const std::string& hostId,
                                                                  const std::string& installId,
                                                                  std::string& error) const {
    const std::optional<std::string> body =
        askHost(stop, hostId, "POST", wire::installFilesRoute, wire::writeInstallAsk(installId),
                largestListing, error);
    if (!body) {
        return std::nullopt;
    }
    std::optional<std::vector<wire::RomFile>> files = wire::readInstallFiles(*body);
    if (!files) {
        error = "its answer is not a file list";
    }
    return files;
}

std::optional<std::string> LanNode::installChunkOf(const std::stop_token& stop,
                                                   const std::string& hostId,
                                                   const std::string& installId,
                                                   const std::string& path, std::uint64_t offset,
                                                   std::uint64_t length, std::string& error) const {
    return askHost(stop, hostId, "POST", wire::romChunkRoute,
                   wire::write(wire::RomAsk{wire::RomKind::Install, 0, installId + "/" + path,
                                            offset, length}),
                   wire::romChunkBytes, error);
}

std::optional<std::string> LanNode::frameGenModulesOf(const std::stop_token& stop,
                                                      const std::string& hostId,
                                                      std::string& error) const {
    return askHost(stop, hostId, "GET", wire::frameGenModulesRoute, {}, largestShaders, error);
}

std::optional<std::vector<wire::ListedProfile>> LanNode::profilesOf(const std::stop_token& stop,
                                                                    const std::string& hostId,
                                                                    std::string& error) const {
    const std::optional<std::string> body =
        askHost(stop, hostId, "GET", wire::profilesRoute, {}, largestNotice, error);
    if (!body) {
        return std::nullopt;
    }
    std::optional<std::vector<wire::ListedProfile>> listed = wire::readProfileListing(*body);
    if (!listed) {
        error = "its answer is not a list of profiles";
    }
    return listed;
}

bool LanNode::askCopy(const std::stop_token& stop, const std::string& hostId,
                      const std::string& profileId, std::string& error) const {
    return askHost(stop, hostId, "POST", wire::profileCopyRoute,
                   wire::write(wire::ProfileAsk{profileId}), largestNotice, error)
        .has_value();
}

std::optional<wire::CopyVerdict> LanNode::copyStatus(const std::stop_token& stop,
                                                     const std::string& hostId,
                                                     const std::string& profileId,
                                                     std::string& error) const {
    const std::optional<std::string> body =
        askHost(stop, hostId, "POST", wire::profileCopyStatusRoute,
                wire::write(wire::ProfileAsk{profileId}), largestNotice, error);
    if (!body) {
        return std::nullopt;
    }
    std::optional<wire::CopyVerdict> verdict = wire::readCopyVerdict(*body);
    if (!verdict) {
        error = "its answer is not a copy's verdict";
    }
    return verdict;
}

std::optional<std::string> LanNode::copyLogin(const std::stop_token& stop,
                                              const std::string& hostId, wire::LoginStore store,
                                              std::string& error) const {
    const std::string ask = wire::write(wire::LoginAsk{store});
    if (!askHost(stop, hostId, "POST", wire::loginRoute, ask, largestNotice, error)) {
        return std::nullopt;
    }
    const auto until = std::chrono::steady_clock::now() + loginPatience;
    while (!stop.stop_requested() && std::chrono::steady_clock::now() < until) {
        std::this_thread::sleep_for(playPoll);
        const std::optional<net::WebClient::Answer> answer =
            callHost(stop, hostId, "POST", wire::loginStatusRoute, ask, largestNotice, error);
        if (!answer) {
            // An app in the background loses the network; the ask still stands at the host.
            continue;
        }
        const std::optional<std::string> body = accepted(*answer, error);
        std::optional<wire::LoginVerdict> verdict =
            body ? wire::readLoginVerdict(*body) : std::nullopt;
        if (!verdict) {
            if (body) {
                error = "its answer is not a verdict";
            }
            return std::nullopt;
        }
        if (verdict->verdict == "accepted") {
            return std::move(verdict->login);
        }
        if (verdict->verdict == "declined") {
            error = verdict->refusal.empty() ? "its player declined" : verdict->refusal;
            return std::nullopt;
        }
    }
    if (!stop.stop_requested()) {
        error = "its player did not answer";
    }
    return std::nullopt;
}

bool LanNode::unlink(const std::stop_token& stop, const std::string& peerId,
                     const std::string& profileId, std::string& error) const {
    if (!profiles_.link(profileId, peerId, false, error)) {
        return false;
    }
    std::string told;
    if (!askHost(stop, peerId, "POST", wire::profileUnlinkRoute,
                 wire::write(wire::ProfileAsk{profileId}), largestNotice, told) &&
        !stop.stop_requested()) {
        lucent::warn("lan", "{} was not told the profile {} is unlinked: {}", peerId, profileId,
                     told);
    }
    return true;
}

bool LanNode::forget(const std::string& peerId, std::string& error) {
    std::optional<secrets::crypto::Bytes> secret = book_.secretOf(peerId);
    if (!book_.forget(peerId, error)) {
        if (secret) {
            secrets::wipeBytes(secret->data(), secret->size());
        }
        return false;
    }
    std::string kept;
    if (!profiles_.forgetPeer(peerId, kept)) {
        lucent::warn("lan", "the profiles linked with {} stay linked: {}", peerId, kept);
    }
    const std::vector<Sighting> seen = sightings();
    const auto peer = std::ranges::find(seen, peerId, &Sighting::id);
    {
        const std::lock_guard lock{mutex_};
        if (secret && peer != seen.end()) {
            notices_.push_back(Notice{Endpoint{peer->address, peer->port}, std::move(*secret)});
        } else {
            lucent::info("lan", "{} is not told it was removed: {}", peerId,
                         secret ? "it is not on the LAN now" : "its secret cannot be read");
        }
        woken_ = true;
    }
    wake_.notify_all();
    return true;
}

void LanNode::wake() {
    {
        const std::lock_guard lock{mutex_};
        woken_ = true;
    }
    wake_.notify_all();
}

void LanNode::work(const std::stop_token& stop) {
    std::vector<std::string> wasOnline;
    std::chrono::steady_clock::time_point fetched{};
    // A peer that did not answer is asked again sooner, each time later, up to `refetchEvery`.
    std::chrono::seconds again = refetchEvery;
    std::chrono::seconds backoff = lookEvery;
    bool first = true;
    while (!stop.stop_requested()) {
        std::vector<Notice> notices;
        bool woken = false;
        bool news = false;
        {
            std::unique_lock lock{mutex_};
            if (!first) {
                wake_.wait_for(lock, stop, lookEvery, [this] {
                    return woken_;
                });
            }
            woken = std::exchange(woken_, false);
            news = std::exchange(newsDue_, false);
            notices.swap(notices_);
        }
        first = false;
        for (Notice& notice : notices) {
            tell(stop, notice);
            secrets::wipeBytes(notice.secret.data(), notice.secret.size());
        }
        if (stop.stop_requested()) {
            return;
        }
        std::vector<Sighting> online = sightings();
        std::erase_if(online, [this](const Sighting& sighting) {
            return !book_.find(sighting.id);
        });
        for (const Sighting& sighting : online) {
            std::string error;
            if (news && !askHost(stop, sighting.id, "POST", wire::libraryNewsRoute, "{}",
                                 largestNotice, error)) {
                lucent::info("lan", "{} was not told the listing changed: {}", sighting.name,
                             error);
            }
        }
        std::vector<std::string> ids;
        ids.reserve(online.size());
        for (const Sighting& sighting : online) {
            ids.push_back(sighting.id + "@" + sighting.address + ":" +
                          std::to_string(sighting.port));
        }
        std::ranges::sort(ids);
        const auto now = std::chrono::steady_clock::now();
        if (!woken && ids == wasOnline && now - fetched < again) {
            continue;
        }
        wasOnline = std::move(ids);
        fetched = now;
        bool complete = true;
        RemoteLibrary::Answers answers = fetch(stop, online, complete);
        if (stop.stop_requested()) {
            return;
        }
        if (remote_->update(std::move(answers), book_.paired())) {
            changed_();
        }
        if (complete) {
            again = refetchEvery;
            backoff = lookEvery;
        } else {
            again = backoff;
            backoff = std::min(backoff * 2, std::chrono::seconds{refetchEvery});
        }
    }
}

RemoteLibrary::Answers LanNode::fetch(const std::stop_token& stop,
                                      const std::vector<Sighting>& online, bool& complete) {
    std::error_code ec;
    for (const fs::directory_entry& folder : fs::directory_iterator{coverCache_, ec}) {
        if (!book_.find(folder.path().filename().string())) {
            fs::remove_all(folder.path(), ec);
        }
    }
    RemoteLibrary::Answers answers;
    std::vector<RemoteInstalls::Host> installers;
    for (const Sighting& sighting : online) {
        std::optional<secrets::crypto::Bytes> secret = book_.secretOf(sighting.id);
        if (!secret) {
            continue;
        }
        const Peer host{sighting.id, sighting.name};
        const PeerClient client{web_, Endpoint{sighting.address, sighting.port}, stop};
        const net::Result<net::WebClient::Answer> answer = client.call(
            "GET", "/lan/library", {}, PeerClient::Signer{book_.id(), *secret}, largestListing);
        if (answer.stopped()) {
            secrets::wipeBytes(secret->data(), secret->size());
            complete = false;
            return answers;
        }
        std::optional<wire::Listing> listing;
        if (answer && answer->status == ok) {
            listing = wire::readListing(answer->body);
        }
        if (!listing) {
            lucent::warn("lan", "the games of {} cannot be listed: {}", host.name,
                         answer ? "HTTP " + std::to_string(answer->status) : answer.error());
            secrets::wipeBytes(secret->data(), secret->size());
            complete = false;
            continue;
        }
        std::set<fs::path> covers;
        for (const wire::ListedGame& listed : listing->games) {
            const auto kept = [&](const std::string& token) {
                if (token.empty()) {
                    return fs::path{};
                }
                return *covers.insert(coverOf(host, client, *secret, token, coverCache_ / host.id))
                            .first;
            };
            const RemotePictures pictures{.cover = kept(listed.cover),
                                          .icon = kept(listed.icon),
                                          .wide = kept(listed.wide),
                                          .logo = kept(listed.logo)};
            const auto onHome = std::ranges::find(listing->home, listed.id);
            const std::optional<std::size_t> home =
                onHome == listing->home.end()
                    ? std::nullopt
                    : std::optional{static_cast<std::size_t>(onHome - listing->home.begin())};
            std::ranges::move(
                remoteVersions(host, listed, pictures, listing->hosting, home, book_.id()),
                std::back_inserter(answers.games));
        }
        secrets::wipeBytes(secret->data(), secret->size());
        answers.hosts.insert(host.id);
        if (!listing->installs.empty()) {
            installers.push_back(RemoteInstalls::Host{
                .id = host.id, .name = host.name, .revision = listing->installs});
        }
        lucent::info("lan", "{} lists {} games{}{}", host.name, listing->games.size(),
                     listing->hosting.empty() ? "" : ", not streamable: ", listing->hosting);
        for (const fs::directory_entry& kept : fs::directory_iterator{coverCache_ / host.id, ec}) {
            if (kept.is_regular_file(ec) && !covers.contains(kept.path())) {
                fs::remove(kept.path(), ec);
            }
        }
    }
    remoteInstalls_->reach(std::move(installers));
    return answers;
}

fs::path LanNode::coverOf(const Peer& host, const PeerClient& client,
                          const secrets::crypto::Bytes& secret, const std::string& token,
                          const fs::path& folder) const {
    for (const std::string_view extension : coverExtensions) {
        fs::path cached = folder / (token + std::string{extension});
        std::error_code ec;
        if (fs::is_regular_file(cached, ec)) {
            return cached;
        }
    }
    const net::Result<net::WebClient::Answer> answer = client.call(
        "GET", "/lan/cover/" + token, {}, PeerClient::Signer{book_.id(), secret}, largestCover);
    if (answer.stopped()) {
        return {};
    }
    if (!answer || answer->status != ok) {
        lucent::warn("lan", "a cover of {} cannot be had: {}", host.name,
                     answer ? "HTTP " + std::to_string(answer->status) : answer.error());
        return {};
    }
    std::string error;
    fs::path file = folder / (token + std::string{extensionOf(answer->header("Content-Type"))});
    if (!fileio::writeWhole(file, answer->body, error)) {
        lucent::warn("lan", "a cover of {} cannot be kept: {}", host.name, error);
        return {};
    }
    return file;
}

void LanNode::tell(const std::stop_token& stop, const Notice& notice) const {
    const PeerClient client{web_, notice.endpoint, stop};
    const net::Result<net::WebClient::Answer> answer = client.call(
        "POST", "/lan/unpair", "{}", PeerClient::Signer{book_.id(), notice.secret}, largestNotice);
    if (answer && answer->status == ok) {
        lucent::info("lan", "the unpaired " OPENSU_DISPLAY_NAME " at {} was told",
                     notice.endpoint.address);
    } else if (!answer.stopped()) {
        lucent::info("lan", "the unpaired " OPENSU_DISPLAY_NAME " at {} was not told: {}",
                     notice.endpoint.address,
                     answer ? "HTTP " + std::to_string(answer->status) : answer.error());
    }
}

} // namespace opensu::lan
