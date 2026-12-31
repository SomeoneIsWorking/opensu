// LAN pairing and remote libraries between openSUs in one process: real listeners on
// loopback, the discovery each node would get from Avahi stood in by a shared directory of
// announcements. Pairing shows the same code on both sides and leaves both books holding the same
// secret; each then lists the other's installed games and covers; an unpaired openSU learns
// only the name; signed requests that are forged, late or repeated are refused, and their bodies
// sealed; forgetting revokes both sides. Saves shared both ways follow the player: pulled before a
// game, pushed after, a conflict left for the player to pick, every replaced save backed up. ROMs a
// paired host lists are imported in sealed chunks, resumed from a part, checked by their hash and
// placed in the guest's ROM folder; a path outside the host's folders is refused. With
// `--system-discovery` two nodes find each other through the system's DNS-SD daemon instead and
// pair.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include "lan/dns_sd.hpp"
#include "lan/host_pairing.hpp"
#include "lan/install_desk.hpp"
#include "lan/install_shelf.hpp"
#include "lan/install_wire.hpp"
#include "lan/lan_listener.hpp"
#include "lan/lan_node.hpp"
#include "lan/pairing_keys.hpp"
#include "lan/peer_book.hpp"
#include "lan/peer_client.hpp"
#include "lan/remote_installs.hpp"
#include "lan/remote_library.hpp"
#include "lan/request_signature.hpp"
#include "lan/rom_import.hpp"
#include "lan/rom_shelf.hpp"
#include "lan/shared_library.hpp"
#include "lan/wire.hpp"
#include "library/emulator_catalog.hpp"
#include "library/rom_tree.hpp"
#include "net/web_client.hpp"
#include "profiles/profile_book.hpp"
#include "save_sync/save_bundle.hpp"
#include "save_sync/save_sync.hpp"
#include "secrets/crypto.hpp"
#include "secrets/secret.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using lan::GuestPairing;

[[noreturn]] void fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    std::exit(1);
}

void expect(bool condition, const char* what) {
    if (!condition) {
        fail(what);
    }
}

/// What `held` holds, failing with `what` when it holds nothing.
template <typename T> T must(std::optional<T> held, const char* what) {
    if (!held) {
        fail(what);
    }
    return std::move(*held);
}

bool waitFor(const std::function<bool()>& holds) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{20};
    while (std::chrono::steady_clock::now() < until) {
        if (holds()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{20});
    }
    return holds();
}

/// Every node's announcement, as Avahi would resolve them on loopback.
class Directory {
  public:
    void announce(const lan::Announcement& self) {
        const std::lock_guard lock{mutex_};
        announced_[self.id] = lan::Sighting{self.id, self.name, "127.0.0.1", self.port};
    }
    void withdraw(const std::string& id) {
        const std::lock_guard lock{mutex_};
        announced_.erase(id);
    }
    /// Whether `id` is heard on the LAN, as a machine that leaves and comes back.
    void hear(const std::string& id, bool heard) {
        const std::lock_guard lock{mutex_};
        if (heard) {
            unheard_.erase(id);
        } else {
            unheard_.insert(id);
        }
    }
    [[nodiscard]] std::vector<lan::Sighting> except(const std::string& id) const {
        const std::lock_guard lock{mutex_};
        std::vector<lan::Sighting> seen;
        for (const auto& [peer, sighting] : announced_) {
            if (peer != id && !unheard_.contains(peer)) {
                seen.push_back(sighting);
            }
        }
        return seen;
    }

  private:
    mutable std::mutex mutex_;
    std::map<std::string, lan::Sighting> announced_;
    std::set<std::string> unheard_;
};

class DirectoryDiscovery final : public lan::ServiceDiscovery {
  public:
    DirectoryDiscovery(Directory& directory, lan::Announcement self)
        : directory_{directory}, self_{std::move(self)} {
        directory_.announce(self_);
    }
    ~DirectoryDiscovery() override {
        directory_.withdraw(self_.id);
    }
    DirectoryDiscovery(const DirectoryDiscovery&) = delete;
    DirectoryDiscovery& operator=(const DirectoryDiscovery&) = delete;
    DirectoryDiscovery(DirectoryDiscovery&&) = delete;
    DirectoryDiscovery& operator=(DirectoryDiscovery&&) = delete;

    [[nodiscard]] std::vector<lan::Sighting> sightings() const override {
        return directory_.except(self_.id);
    }
    [[nodiscard]] std::string announcedName() const override {
        return self_.name;
    }

  private:
    Directory& directory_;
    lan::Announcement self_;
};

/// One openSU: its node, its remote games, how often they changed, and where it keeps saves.
struct Node {
    using Discover = decltype(lan::LanNode::Setup::discovery);

    Node(const fs::path& root, const std::string& name, Directory& directory)
        : Node{root, name, [&directory](const lan::Announcement& self, std::string& /*error*/) {
                   return std::make_unique<DirectoryDiscovery>(directory, self);
               }} {
    }

    Node(const fs::path& root, const std::string& name, Discover discover)
        : remote{std::make_shared<lan::RemoteLibrary>()}, saves{root / name / "saves"},
          state{root / name / "state"},
          sync{save_sync::SaveSync::Setup{
              .versionsFile = state / "save-sync.json",
              .backups = state,
              .staging = state / "saves-incoming",
              .runnerSaves = saves,
              .inUse =
                  [this](const library::Game&, const library::saves::EmulatorSaves&) {
                      const std::lock_guard lock{mutex};
                      return busy;
                  },
              .changed =
                  [this] {
                      ++savesChanged;
                  },
              .seatOf =
                  [this](const std::string& profile) {
                      return profiles.seatOf(profile);
                  }}},
          profiles{root / name / "profiles.json"},
          node{lan::LanNode::Setup{
              .bookFile = root / name / "lan.json",
              .lockFile = root / name / "lan.lock",
              .secrets = secrets::SecretStore{root / name / "secrets", false},
              .coverCache = root / name / "covers",
              .name = name,
              .port = 0,
              .remote = remote,
              .changed =
                  [this] {
                      ++changes;
                  },
              .saves = sync,
              .profiles = profiles,
              .play = [this](const lan::Peer& peer, const lan::wire::PlayChoice& choice,
                             const std::string& profile, bool /*linked*/,
                             const lan::StreamKeys& keys) -> lan::PlayOutcome {
                  const std::lock_guard lock{mutex};
                  if (!refusePlay.empty()) {
                      return {.port = std::nullopt,
                              .waiting = false,
                              .joined = false,
                              .continued = false,
                              .refusal = refusePlay};
                  }
                  played = peer.name + " " + choice.game + " " + profile;
                  playedScreen =
                      std::to_string(choice.screenWidth) + "x" +
                      std::to_string(choice.screenHeight) + (choice.join ? " join" : "") +
                      (choice.takeOver ? " take over" : "") + (choice.motion ? " with motion" : "");
                  playKeys = keys;
                  if (!joinVerdicts.empty()) {
                      return {.port = std::nullopt,
                              .waiting = true,
                              .joined = true,
                              .continued = false,
                              .refusal = {}};
                  }
                  return {.port = streamPort,
                          .waiting = false,
                          .joined = false,
                          .continued = false,
                          .refusal = {}};
              },
              .playStatus = [this](const lan::Peer& /*peer*/, const std::string& /*game*/)
                  -> std::optional<lan::wire::PlayVerdict> {
                  const std::lock_guard lock{mutex};
                  if (joinVerdicts.empty()) {
                      return std::nullopt;
                  }
                  lan::wire::PlayVerdict verdict = joinVerdicts.front();
                  joinVerdicts.erase(joinVerdicts.begin());
                  return verdict;
              },
              .close =
                  [this](const lan::Peer& peer, const std::string& game) {
                      const std::lock_guard lock{mutex};
                      closeAsked = peer.name + " " + game;
                      if (closeVerdicts.empty()) {
                          return lan::wire::PlayVerdict{.verdict = "closed", .port = 0, .why = {}};
                      }
                      lan::wire::PlayVerdict verdict = closeVerdicts.front();
                      closeVerdicts.erase(closeVerdicts.begin());
                      return verdict;
                  },
              .invited = [this](const lan::Peer& peer,
                                const lan::wire::Invitation& game) -> std::optional<std::string> {
                  const std::lock_guard lock{mutex};
                  if (!refuseInvite.empty()) {
                      return refuseInvite;
                  }
                  invitedTo = peer.name + " " + game.game + " " + game.title;
                  return std::nullopt;
              },
              .portInvited =
                  [this](const lan::Peer& peer, const lan::wire::PortInvitation& invitation) {
                      const std::lock_guard lock{mutex};
                      invitedTo = peer.name + " " + invitation.title + " " + invitation.port + " " +
                                  invitation.code;
                  },
              .batteryLow = {},
              .joinAsked = [this](const lan::Peer& peer,
                                  const lan::wire::JoinAsk& ask) -> std::optional<std::string> {
                  const std::lock_guard lock{mutex};
                  passedAsk = peer.name + " " + ask.asker + " " + ask.name + " " + ask.title +
                              (ask.takeOver ? " take over" : "");
                  return std::nullopt;
              },
              .joinAnswered = [this](const lan::Peer& peer, const lan::wire::JoinAnswer& answer)
                  -> std::optional<std::string> {
                  const std::lock_guard lock{mutex};
                  if (!refuseAnswer.empty()) {
                      return refuseAnswer;
                  }
                  joinAnswer =
                      peer.name + " " + answer.asker + (answer.allow ? " allow" : " decline");
                  return std::nullopt;
              },
              .launchAsked = [this](const lan::Peer& peer, const lan::wire::LaunchQuestion& asked)
                  -> std::optional<std::string> {
                  const std::lock_guard lock{mutex};
                  launchAsked = peer.name + " " + asked.game + " " + asked.request + " " +
                                asked.text + " " + asked.answers.at(1).label + "=" +
                                asked.answers.at(1).value;
                  return std::nullopt;
              },
              .launchAnswered = [this](const lan::Peer& peer, const lan::wire::LaunchAnswer& answer)
                  -> std::optional<std::string> {
                  const std::lock_guard lock{mutex};
                  launchAnswer = peer.name + " " + answer.game + " " + answer.request + " " +
                                 answer.value.value_or("cancel");
                  return std::nullopt;
              },
              .fileAsked = [this](const lan::Peer& peer,
                                  const lan::wire::FileAsk& ask) -> std::optional<std::string> {
                  const std::lock_guard lock{mutex};
                  fileAsked = peer.name + " " + std::to_string(ask.request) +
                              (ask.open ? " open" : " closed");
                  return std::nullopt;
              },
              .fileStepped = [](const lan::Peer& /*peer*/, const lan::wire::FileStep& step,
                                std::string& why) -> std::optional<lan::wire::FileReply> {
                  if (step.request != 7) {
                      why = "no request for a file waits for it";
                      return std::nullopt;
                  }
                  // More than a listener takes, as a folder of ROMs is.
                  lan::wire::FileCard card{.folder = step.text};
                  for (int file = 0; file < 2000; ++file) {
                      const std::string name = "Game " + std::to_string(file) + ".sfc";
                      card.listed.push_back({.name = name, .path = step.text + "/" + name});
                  }
                  return lan::wire::FileReply{.card = std::move(card)};
              },
              .frameGenModules = {},
              .logins = {.missing =
                             [this](lan::wire::LoginStore store) {
                                 const std::lock_guard lock{mutex};
                                 return store != lan::wire::LoginStore::Epic && login.empty()
                                            ? "it is not signed in to " +
                                                  std::string{lan::wire::label(store)}
                                            : std::string{};
                             },
                         .exported = [this](lan::wire::LoginStore store,
                                            std::string&) -> std::optional<std::string> {
                             const std::lock_guard lock{mutex};
                             return std::string{lan::wire::key(store)} + login;
                         }},
              .roms = lan::RomImport::Setup{.selfId = {},
                                            .staging = state / "lan-roms",
                                            .link = {},
                                            .place =
                                                [](const lan::RomImport::Item&,
                                                   const lan::RomImport::File& file,
                                                   const fs::path& staged, std::string& error) {
                                                    return library::roms::FileTree{}.place(
                                                        file.folder, file.place, staged, error);
                                                },
                                            .changed =
                                                [] {
                                                }},
              .discovery = std::move(discover),
              .heard = {}}} {
    }

    /// Why this side's saves cannot be replaced now; empty when they can.
    void setBusy(std::string why) {
        const std::lock_guard lock{mutex};
        busy = std::move(why);
    }

    [[nodiscard]] lan::Endpoint endpoint() const {
        return lan::Endpoint{"127.0.0.1", node.status().port};
    }

    std::shared_ptr<lan::RemoteLibrary> remote;
    std::atomic<int> changes{0};
    std::atomic<int> savesChanged{0};
    std::mutex mutex;
    std::string busy;
    /// What `play` answers: the refusal, else the port; and what it was last asked.
    std::string refusePlay;
    static constexpr std::uint16_t streamPort = 4242;
    std::string played;
    std::string playedScreen;
    lan::StreamKeys playKeys;
    /// While any are left, an ask to play waits and each `/lan/play/status` takes the next.
    std::vector<lan::wire::PlayVerdict> joinVerdicts;
    /// Each `/lan/close` takes the next; none left, the game closed.
    std::vector<lan::wire::PlayVerdict> closeVerdicts;
    std::string closeAsked;
    std::string refuseInvite;
    std::string invitedTo;
    /// The ask to join passed here last, and the answer to one; refused with `refuseAnswer`.
    std::string passedAsk;
    std::string joinAnswer;
    std::string refuseAnswer;
    /// The launch question passed here last, and the answer to one.
    std::string launchAsked;
    std::string launchAnswer;
    std::string fileAsked;
    /// What this side's fumarole exports as its Steam sign-in; empty when it is not signed in.
    std::string login;
    fs::path saves;
    fs::path state;
    save_sync::SaveSync sync;
    profiles::ProfileBook profiles;
    lan::LanNode node;
};

/// A catalog with the built-in mGBA core, which keeps Game Boy saves in the runner's folder.
library::roms::EmulatorCatalog runnerCatalog() {
    library::roms::EmulatorEntry entry;
    entry.id = "mgba-core";
    entry.name = "mGBA (libretro)";
    entry.systems = {"gb"};
    entry.core = "mgba_libretro";
    return library::roms::EmulatorCatalog{{entry}};
}

/// The same Game Boy ROM, installed on each openSU, on the built-in runner.
library::Game runnerGame() {
    library::Game game;
    game.id = "rom:/r/Test.gb";
    game.source = library::Source::Rom;
    game.sourceId = "gb";
    game.title = "Test";
    game.file = "/r/Test.gb";
    game.installed = true;
    library::EmulatorOption option;
    option.name = "mGBA (libretro)";
    option.id = "mgba-core";
    option.installed = true;
    game.emulatorOptions = {option};
    game.emulator = option.name;
    return game;
}

library::Game installedGame(const std::string& id, const std::string& title,
                            const fs::path& cover) {
    library::Game game;
    game.id = id;
    game.source = library::Source::Own;
    game.title = title;
    game.installed = true;
    game.artwork = cover;
    return game;
}

void writeFile(const fs::path& file, const std::string& bytes) {
    fs::create_directories(file.parent_path());
    std::ofstream out{file, std::ios::binary};
    out << bytes;
}

std::string readFile(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
}

/// `guest` pairs with `host` and the player at the host answers `accept`; the phase it ends in.
GuestPairing::Phase pairUp(Node& guest, Node& host, bool accept) {
    std::string refusal;
    expect(guest.node.pair(host.node.id(), refusal),
           "a found " OPENSU_DISPLAY_NAME " can be asked to pair");
    expect(waitFor([&host] {
               return host.node.question().has_value();
           }),
           "the host asks its player");
    const lan::HostPairing::Question question = must(host.node.question(), "a question");
    expect(question.guest.id == guest.node.id(), "it names the guest");
    expect(waitFor([&guest] {
               const auto state = guest.node.asking();
               return state && state->phase == GuestPairing::Phase::Waiting;
           }),
           "the guest waits for the host's player");
    expect(must(guest.node.asking(), "a pairing").code == question.code &&
               question.code.size() == 7,
           "both screens show the same six-digit code");
    std::string error;
    expect(host.node.answer(question.guest.id, accept, error), "the answer is kept");
    expect(waitFor([&guest] {
               const auto state = guest.node.asking();
               return state && state->phase != GuestPairing::Phase::Waiting;
           }),
           "the guest hears the answer");
    const GuestPairing::Phase phase = must(guest.node.asking(), "a pairing").phase;
    guest.node.endAsking();
    return phase;
}

void pairedNodesListEachOthersGames(const fs::path& root) {
    Directory directory;
    Node host{root, "Living room", directory};
    Node guest{root, "Desk", directory};
    Node stranger{root, "Stranger", directory};
    const fs::path cover = root / "art" / "cover.png";
    writeFile(cover, "not really a png");
    library::Game uninstalled = installedGame("own:3", "Gone", {});
    uninstalled.installed = false;
    library::Game moved = installedGame("own:4", "Moved", {});
    moved.unavailable = "/games/moved.sh is not there any more";
    host.node.share({installedGame("own:1", "Shared game", cover), uninstalled, moved}, {}, {});
    guest.node.share({installedGame("own:9", "Guest game", {})}, {}, {});

    expect(waitFor([&guest] {
               return guest.node.sightings().size() == 2;
           }),
           "each " OPENSU_DISPLAY_NAME " finds the others");
    expect(guest.node.paired().empty() && guest.remote->games().empty(),
           "nothing is listed before pairing");

    expect(pairUp(stranger, host, false) == GuestPairing::Phase::Declined,
           "a declined pairing says so");
    expect(stranger.node.paired().empty() && host.node.paired().empty(),
           "and neither side keeps the other");

    std::string refusal;
    expect(stranger.node.pair(host.node.id(), refusal) && waitFor([&stranger] {
               const auto state = stranger.node.asking();
               return state && state->phase == GuestPairing::Phase::Waiting;
           }),
           "another asks to pair");
    stranger.node.endAsking();
    std::string answerError;
    expect(host.node.answer(stranger.node.id(), true, answerError),
           "the host's player accepts after it gave up");
    std::this_thread::sleep_for(std::chrono::milliseconds{2500});
    expect(host.node.paired().empty(), "the host does not keep a guest that never heard it");

    expect(pairUp(guest, host, true) == GuestPairing::Phase::Paired, "an accepted pairing pairs");
    expect(host.node.paired().size() == 1 && host.node.paired().front().name == "Desk" &&
               guest.node.paired().size() == 1 && guest.node.paired().front().name == "Living room",
           "both books keep the other");

    expect(waitFor([&guest] {
               return guest.remote->games().size() == 1;
           }),
           "the guest lists the host's installed game, not one whose file is gone");
    const library::Game listed = guest.remote->games().front();
    expect(listed.source == library::Source::Remote && listed.title == "Shared game" &&
               listed.hostName == "Living room" && listed.hostId == host.node.id() &&
               listed.sourceId == "own:1" && listed.launch.empty(),
           "marked with its host and its id there");
    expect(!listed.artwork.empty() && readFile(listed.artwork) == "not really a png" &&
               listed.artwork.extension() == ".png",
           "its cover is the host's, cached here");
    expect(guest.changes > 0, "the guest was told its remote games changed");
    library::Game iconOnly = installedGame("own:4", "Icon only", {});
    iconOnly.icon = root / "art" / "icon.png";
    writeFile(iconOnly.icon, "an icon");
    host.node.share({installedGame("own:1", "Shared game", cover), iconOnly}, {}, {});
    expect(waitFor([&guest] {
               return guest.remote->games().size() == 2;
           }),
           "the guest lists a second game");
    const std::vector<library::Game> twoListed = guest.remote->games();
    const auto withIcon = std::ranges::find(twoListed, "Icon only", &library::Game::title);
    expect(withIcon != twoListed.end() && withIcon->artwork.empty() &&
               readFile(withIcon->icon) == "an icon",
           "a game with only its own icon brings that icon, cached here");
    library::Game ownArt = installedGame("own:5", "Own banner", cover);
    ownArt.ownCover = true;
    ownArt.artworkWide = root / "art" / "wide.png";
    ownArt.logo = root / "art" / "logo.png";
    writeFile(ownArt.artworkWide, "a banner");
    writeFile(ownArt.logo, "a logo");
    host.node.share({installedGame("own:1", "Shared game", cover), ownArt}, {}, {});
    expect(waitFor([&guest] {
               const std::vector<library::Game> games = guest.remote->games();
               const auto own = std::ranges::find(games, "Own banner", &library::Game::title);
               return own != games.end() && readFile(own->artworkWide) == "a banner" &&
                      readFile(own->logo) == "a logo";
           }),
           "a game that brings its own banner and logo shows them on the guest");
    host.node.share({installedGame("own:1", "Shared game", cover), uninstalled}, {}, {});
    expect(waitFor([&guest] {
               return guest.remote->games().size() == 1;
           }),
           "and drops it when the host does");

    std::string playError;
    const std::string guestPlayer = guest.profiles.first().id;
    const std::function<void()> noWait = [] {
        throw std::logic_error{"the host's player was not to be asked"};
    };
    const std::optional<lan::LanNode::PlayOffer> offer =
        guest.node.askToPlay(std::stop_token{}, host.node.id(),
                             lan::wire::PlayChoice{.game = listed.sourceId,
                                                   .screenWidth = 1280,
                                                   .screenHeight = 800,
                                                   .takeOver = true,
                                                   .motion = true},
                             guestPlayer, noWait, playError);
    expect(offer && offer->stream.port == Node::streamPort && offer->stream.address == "127.0.0.1",
           "the host agrees to stream its game and says where");
    {
        const std::lock_guard lock{host.mutex};
        expect(host.played == "Desk own:1 " + host.profiles.first().id,
               "the host is asked by the guest for that game, played as the host's first profile: "
               "the guest's is not linked with it");
        expect(
            host.playedScreen == "1280x800 take over with motion",
            "the host learns the screen the guest plays on, that it asks for the seat and that its "
            "pad has motion sensors");
        expect(offer && offer->keys.host == host.playKeys.host &&
                   offer->keys.guest == host.playKeys.guest && offer->keys.host.size() == 32 &&
                   offer->keys.host != offer->keys.guest,
               "both sides hold one pair of session keys, one for each way");
        host.refusePlay = "a game is already running there";
    }
    expect(!guest.node.askToPlay(std::stop_token{}, host.node.id(),
                                 lan::wire::PlayChoice{listed.sourceId}, guestPlayer, noWait,
                                 playError) &&
               playError.find("a game is already running there") != std::string::npos,
           "a host that cannot stream says why");
    expect(!guest.node.askToPlay(std::stop_token{}, host.node.id(), lan::wire::PlayChoice{"own:2"},
                                 guestPlayer, noWait, playError),
           "a game the host does not list is not streamed");
    expect(!guest.node.askToPlay(std::stop_token{}, host.node.id(),
                                 lan::wire::PlayChoice{listed.sourceId, "Nope"}, guestPlayer,
                                 noWait, playError) &&
               playError.find("it does not offer Nope") != std::string::npos,
           "a way the host does not list for that game is refused");
    {
        const std::lock_guard lock{host.mutex};
        host.refusePlay.clear();
    }
    const profiles::Profile ana =
        test::need(host.profiles.add("Ana", playError), "the host has a second profile");
    expect(host.profiles.link(ana.id, guest.node.id(), true, playError), "linked with the guest");
    const std::optional<lan::LanNode::PlayOffer> again = guest.node.askToPlay(
        std::stop_token{}, host.node.id(),
        lan::wire::PlayChoice{.game = listed.sourceId, .join = true}, ana.id, noWait, playError);
    expect(again && offer && again->keys.host != offer->keys.host,
           "each session has keys of its own");
    {
        const std::lock_guard lock{host.mutex};
        expect(host.played == "Desk own:1 " + ana.id,
               "a guest playing as a profile linked with the host plays as it there");
        expect(host.playedScreen == "0x0 join",
               "the host learns that the guest wants a seat beside the others, so it takes none "
               "from the profile that plays there");
    }
    std::stop_source quitting;
    quitting.request_stop();
    std::string stopError;
    expect(!guest.node.askToPlay(quitting.get_token(), host.node.id(),
                                 lan::wire::PlayChoice{listed.sourceId}, ana.id, noWait,
                                 stopError) &&
               stopError.empty(),
           "a request on a requested stop comes to nothing, and no error");
    {
        const std::lock_guard lock{host.mutex};
        host.joinVerdicts = {{.verdict = "waiting", .port = 0, .why = {}},
                             {.verdict = "accepted", .port = Node::streamPort, .why = {}}};
    }
    bool told = false;
    const std::optional<lan::LanNode::PlayOffer> joined = guest.node.askToPlay(
        std::stop_token{}, host.node.id(), lan::wire::PlayChoice{listed.sourceId}, ana.id,
        [&told] {
            told = true;
        },
        playError);
    expect(told && joined && joined->joined && joined->stream.port == Node::streamPort,
           "a guest asking to join waits for the host's player, then gets the stream's port");
    {
        const std::lock_guard lock{host.mutex};
        expect(joined && joined->keys.host == host.playKeys.host,
               "the keys of a join are those of the ask");
        host.joinVerdicts = {{.verdict = "declined", .port = 0, .why = {}}};
    }
    expect(!guest.node.askToPlay(
               std::stop_token{}, host.node.id(), lan::wire::PlayChoice{listed.sourceId}, ana.id,
               [] {
               },
               playError) &&
               playError == "its player declined",
           "a guest the host's player declines is told so");
    host.node.playing(listed.sourceId, {.profiles = {ana.id}});
    std::string closeError;
    expect(!guest.node.askToClose(std::stop_token{}, host.node.id(), "own:unlisted", ana.id,
                                  closeError),
           "a game the host does not list cannot be closed there");
    {
        const std::lock_guard lock{host.mutex};
        expect(host.closeAsked.empty(), "and the host's close is never reached");
        host.closeVerdicts = {{.verdict = "waiting", .port = 0, .why = {}},
                              {.verdict = "closed", .port = 0, .why = {}}};
    }
    expect(guest.node.askToClose(std::stop_token{}, host.node.id(), listed.sourceId, guestPlayer,
                                 closeError),
           "a paired guest closes one as any profile and waits for it to close");
    {
        const std::lock_guard lock{host.mutex};
        expect(host.closeAsked == "Desk own:1", "the host hears who closes which game");
        host.closeVerdicts = {{.verdict = "declined", .port = 0, .why = "not saved: no space"}};
    }
    expect(!guest.node.askToClose(std::stop_token{}, host.node.id(), listed.sourceId, ana.id,
                                  closeError) &&
               closeError == "not saved: no space",
           "a game that does not close says why");
    host.node.playing({}, {});
    std::string inviteError;
    expect(host.node.invite(std::stop_token{}, guest.node.id(),
                            lan::wire::Invitation{"game-1", "Host game"}, inviteError),
           "a host's invitation reaches a paired guest");
    {
        const std::lock_guard lock{guest.mutex};
        expect(guest.invitedTo.ends_with("game-1 Host game"), "with the game and its title");
        guest.refuseInvite = "it is in a game";
    }
    expect(!host.node.invite(std::stop_token{}, guest.node.id(),
                             lan::wire::Invitation{"game-1", "Host game"}, inviteError) &&
               inviteError == "it is in a game",
           "a guest that will not be asked says why");
    expect(host.node.invite(std::stop_token{}, guest.node.id(),
                            lan::wire::PortInvitation{"Crossing", "Example", "CROSSING-1"},
                            inviteError),
           "an invitation to a port's online game reaches it too");
    {
        const std::lock_guard lock{guest.mutex};
        expect(guest.invitedTo.ends_with("Crossing Example CROSSING-1"),
               "with the port and the code to join with");
    }
    std::string passError;
    expect(host.node.passJoinAsk(
               std::stop_token{}, guest.node.id(),
               lan::wire::JoinAsk{
                   .asker = "friend-id", .name = "Tablet", .title = "Host game", .takeOver = true},
               passError),
           "a host passes an ask to join to the " OPENSU_DISPLAY_NAME " its player plays from");
    {
        const std::lock_guard lock{guest.mutex};
        expect(guest.passedAsk.ends_with(" friend-id Tablet Host game take over"),
               "with who asks, its name, the game and that it asks for the seat");
    }
    expect(guest.node.answerJoinAsk(std::stop_token{}, host.node.id(),
                                    lan::wire::JoinAnswer{.asker = "friend-id", .allow = true},
                                    passError),
           "that " OPENSU_DISPLAY_NAME "'s player answers the host");
    {
        const std::lock_guard lock{host.mutex};
        expect(host.joinAnswer.ends_with(" friend-id allow"), "the host hears who and the answer");
        host.refuseAnswer = "no ask passed to it waits";
    }
    expect(!guest.node.answerJoinAsk(std::stop_token{}, host.node.id(),
                                     lan::wire::JoinAnswer{.asker = "friend-id", .allow = false},
                                     passError) &&
               passError == "no ask passed to it waits",
           "an answer the host has no ask for is refused with why");
    expect(host.node.passLaunchQuestion(
               std::stop_token{}, guest.node.id(),
               lan::wire::LaunchQuestion{.game = "game-1",
                                         .title = "Host game",
                                         .request = "route",
                                         .text = "How?",
                                         .answers = {{.label = "Play", .value = "0"},
                                                     {.label = "Settings", .value = "1"}}},
               passError),
           "a host passes what a launch asks to its player's " OPENSU_DISPLAY_NAME);
    for (const std::optional<std::string>& value :
         {std::optional<std::string>{"1"}, std::optional<std::string>{}}) {
        expect(guest.node.answerLaunchQuestion(
                   std::stop_token{}, host.node.id(),
                   lan::wire::LaunchAnswer{.game = "game-1", .request = "route", .value = value},
                   passError),
               "the player's answer reaches the host");
        const std::lock_guard lock{host.mutex};
        expect(host.launchAnswer.ends_with(" game-1 route " + value.value_or("cancel")),
               "with the game, the question and the answer");
    }
    {
        const std::lock_guard lock{guest.mutex};
        expect(guest.launchAsked.ends_with(" game-1 route How? Settings=1"),
               "the question arrives with its answers");
    }
    expect(host.node.passFileAsk(std::stop_token{}, guest.node.id(),
                                 lan::wire::FileAsk{.request = 7, .open = true}, passError),
           "a host passes its game's request for a file to its player's " OPENSU_DISPLAY_NAME);
    {
        const std::lock_guard lock{guest.mutex};
        expect(guest.fileAsked.ends_with(" 7 open"), "it arrives");
    }
    const std::optional<lan::wire::FileReply> folder = guest.node.stepFileRequest(
        std::stop_token{}, host.node.id(),
        lan::wire::FileStep{
            .request = 7, .kind = lan::wire::FileStep::Kind::Enter, .text = "/games"},
        passError);
    expect(folder && folder->card && folder->card->listed.size() == 2000 &&
               folder->card->listed.back().path == "/games/Game 1999.sfc",
           "the player sees a large folder of the host's");
    expect(!guest.node.stepFileRequest(std::stop_token{}, host.node.id(),
                                       lan::wire::FileStep{.request = 8}, passError) &&
               passError == "no request for a file waits for it",
           "a step on a request that is over is refused with why");
    expect(waitFor([&host] {
               return host.remote->games().size() == 1 &&
                      host.remote->games().front().title == "Guest game";
           }),
           "the pairing works both ways: the host lists the guest's game");

    net::WebClient web;
    std::string error;
    const lan::PeerClient toHost{web, host.endpoint(), std::stop_token{}};
    const auto hello =
        web.get(std::stop_token{},
                "http://127.0.0.1:" + std::to_string(host.endpoint().port) + "/lan/hello");
    const auto said = hello ? lan::wire::readHello(*hello) : std::nullopt;
    expect(said && said->id == host.node.id() && said->name == "Living room",
           "anyone may ask its name");
    const secrets::crypto::Bytes guessed = secrets::crypto::randomBytes(secrets::crypto::keyBytes);
    const std::string strangerId = stranger.node.id();
    const auto refused = toHost.call("GET", "/lan/library", {},
                                     lan::PeerClient::Signer{strangerId, guessed}, 1 << 20);
    expect(!refused && refused.error().find("not paired") != std::string::npos,
           "an unpaired " OPENSU_DISPLAY_NAME " is refused the library");
    const std::string guestId = guest.node.id();
    const auto forged =
        toHost.call("GET", "/lan/library", {}, lan::PeerClient::Signer{guestId, guessed}, 1 << 20);
    expect(!forged, "a request in the guest's name without its secret is refused");

    expect(host.node.forget(guest.node.id(), error), "the host forgets the guest");
    expect(host.node.paired().empty(), "the host's book drops it");
    expect(waitFor([&guest] {
               return guest.node.paired().empty();
           }),
           "the guest is told and forgets the host");
    expect(waitFor([&guest] {
               return guest.remote->games().empty();
           }),
           "the host's games leave the guest's library");
    expect(waitFor([&listed] {
               return !fs::exists(listed.artwork.parent_path());
           }),
           "and their covers its cache");
    expect(waitFor([&host] {
               return host.remote->games().empty();
           }),
           "and the guest's leave the host's");
}

/// How `game`'s install on a host stands as `guest` last heard; nothing when it asked for none.
std::optional<lan::RemoteInstalls::Job> jobOf(Node& guest, const std::string& game) {
    for (const lan::RemoteInstalls::Job& job : guest.node.remoteInstalls().jobs()) {
        if (job.status.game == game) {
            return job;
        }
    }
    return std::nullopt;
}

bool waitForStage(Node& guest, const std::string& game, lan::wire::InstallStage stage) {
    return waitFor([&] {
        const std::optional<lan::RemoteInstalls::Job> job = jobOf(guest, game);
        return job && job->status.stage == stage;
    });
}

/// What the host's loop takes from its desk, waiting for the first.
std::vector<lan::InstallDesk::Order> ordersAt(Node& host) {
    std::vector<lan::InstallDesk::Order> orders;
    static_cast<void>(waitFor([&] {
        orders = host.node.installDesk().take(lan::InstallDesk::Clock::now());
        return !orders.empty();
    }));
    return orders;
}

/// Games are installed on a paired openSU from another: listed apart from the
/// library, asked for, followed while the asker is there and after it was away, their licence
/// answered by the asker, called off, and refused in the host's words.
void gamesAreInstalledOnAPairedOne(const fs::path& root) {
    using lan::wire::InstallStage;
    using Order = lan::InstallDesk::Order;
    const auto now = [] {
        return lan::InstallDesk::Clock::now();
    };
    Directory directory;
    Node host{root, "Attic", directory};
    Node guest{root, "Phone", directory};
    const fs::path cover = root / "art" / "install.png";
    writeFile(cover, "a cover");
    library::Game fish = installedGame("steam:1472560", "I Am Fish", cover);
    fish.source = library::Source::Steam;
    fish.sourceId = "1472560";
    fish.installed = false;
    library::Game other = fish;
    other.id = "steam:2";
    other.sourceId = "2";
    other.title = "Other";
    other.artwork.clear();
    host.node.share({installedGame("own:1", "Shared game", {}), fish}, {}, {});
    host.node.shareInstallable({fish, other});
    expect(waitFor([&guest] {
               return !guest.node.sightings().empty();
           }),
           "the guest finds the host");
    expect(pairUp(guest, host, true) == GuestPairing::Phase::Paired, "they pair");
    expect(waitFor([&guest] {
               return guest.remote->games().size() == 1;
           }),
           "the shared listing holds the installed game alone");

    lan::RemoteInstalls& remote = guest.node.remoteInstalls();
    expect(waitFor([&remote] {
               const auto offers = remote.offers();
               return offers.size() == 1 && offers.front().games != nullptr;
           }),
           "the guest reads what the host could install");
    const lan::RemoteInstalls::Offer offer = remote.offers().front();
    expect(offer.host.name == "Attic" && offer.games->size() == 2 &&
               guest.remote->games().size() == 1,
           "both games that are not installed, which stay out of the guest's library");
    const auto listed =
        std::ranges::find(*offer.games, std::string{"steam:1472560"}, &lan::wire::ListedGame::id);
    expect(listed != offer.games->end() && listed->title == "I Am Fish" && !listed->cover.empty(),
           "with its title and a cover to ask for");
    expect(!remote.cover(offer.host.id, listed->cover),
           "a cover is not fetched before it is wanted");
    remote.wantCover(offer.host.id, listed->cover);
    expect(waitFor([&] {
               return remote.cover(offer.host.id, listed->cover).has_value();
           }) &&
               readFile(must(remote.cover(offer.host.id, listed->cover), "a cover")) == "a cover",
           "and is the host's once it is");

    remote.install(offer.host, "steam:1472560", "I Am Fish");
    std::vector<Order> orders = ordersAt(host);
    expect(orders.size() == 1 && orders[0].kind == Order::Kind::Install &&
               orders[0].game == "steam:1472560" && orders[0].by == "Phone",
           "the host's loop hears who asks for which game");
    expect(host.node.installDesk().asked("steam:1472560") &&
               !host.node.installDesk().asked("steam:2"),
           "the host knows its questions are the guest's to answer");
    host.node.installDesk().report({.game = "steam:1472560",
                                    .title = "I Am Fish",
                                    .stage = InstallStage::Downloading,
                                    .percent = 42,
                                    .done = 42,
                                    .total = 100,
                                    .perSecond = 7,
                                    .secondsLeft = 8},
                                   now());
    expect(waitForStage(guest, "steam:1472560", InstallStage::Downloading), "it is followed");
    const lan::wire::InstallStatus seen = must(jobOf(guest, "steam:1472560"), "a job").status;
    expect(seen.percent == 42 && seen.done == 42 && seen.total == 100 && seen.perSecond == 7 &&
               seen.secondsLeft == 8,
           "with every figure of the host's");

    directory.hear(host.node.id(), false);
    expect(waitFor([&guest] {
               return must(jobOf(guest, "steam:1472560"), "a job").away;
           }),
           "a host out of reach is shown as away, its install kept");
    host.node.installDesk().report(
        {.game = "steam:1472560", .title = "I Am Fish", .stage = InstallStage::Licence}, now());
    directory.hear(host.node.id(), true);
    expect(waitForStage(guest, "steam:1472560", InstallStage::Licence) &&
               !must(jobOf(guest, "steam:1472560"), "a job").away,
           "back in reach, how it stands is picked up again");
    remote.answer(offer.host.id, "steam:1472560", true);
    orders = ordersAt(host);
    expect(orders.size() == 1 && orders[0].kind == Order::Kind::Accept,
           "the guest's player accepts the licence agreement");
    host.node.installDesk().report(
        {.game = "steam:1472560", .title = "I Am Fish", .stage = InstallStage::Finished}, now());
    fish.installed = true;
    host.node.share({installedGame("own:1", "Shared game", {}), fish}, {}, {});
    host.node.shareInstallable({other});
    expect(waitForStage(guest, "steam:1472560", InstallStage::Finished), "its end is heard");
    expect(waitFor([&] {
               const auto offers = remote.offers();
               return guest.remote->games().size() == 2 && offers.size() == 1 &&
                      offers.front().games != nullptr && offers.front().games->size() == 1;
           }),
           "and the game is listed as playable there, no longer as one to install");

    remote.install(offer.host, "steam:2", "Other");
    static_cast<void>(ordersAt(host));
    host.node.installDesk().report(
        {.game = "steam:2", .title = "Other", .stage = InstallStage::Queued}, now());
    expect(waitForStage(guest, "steam:2", InstallStage::Queued), "a second install waits");
    remote.cancel(offer.host.id, "steam:2");
    orders = ordersAt(host);
    expect(orders.size() == 1 && orders[0].kind == Order::Kind::Cancel &&
               orders[0].game == "steam:2",
           "Cancel reaches the host");
    host.node.installDesk().report(
        {.game = "steam:2", .title = "Other", .stage = InstallStage::Cancelled}, now());
    expect(waitForStage(guest, "steam:2", InstallStage::Cancelled), "and its end the guest");
    remote.install(offer.host, "steam:2", "Other");
    static_cast<void>(ordersAt(host));
    host.node.installDesk().report({.game = "steam:2",
                                    .title = "Other",
                                    .stage = InstallStage::Failed,
                                    .note = "There is not enough space."},
                                   now());
    expect(waitForStage(guest, "steam:2", InstallStage::Failed) &&
               must(jobOf(guest, "steam:2"), "a job").status.note == "There is not enough space.",
           "a refusal is the host's own sentence");
}

/// The host's desk: one asker for a game at a time, ended installs told once, and a licence nobody
/// answers declined.
void theInstallDeskKeepsWhoAsked() {
    using Kind = lan::InstallDesk::Order::Kind;
    using lan::wire::InstallStage;
    lan::InstallDesk desk;
    const lan::Peer one{"one", "One"};
    const lan::Peer two{"two", "Two"};
    const lan::InstallDesk::Clock::time_point start{};
    std::string refusal;
    expect(desk.ask(one, "g", refusal) && desk.ask(one, "g", refusal) &&
               desk.take(start).size() == 1,
           "a game asked for again while it is under way goes on");
    expect(!desk.ask(two, "g", refusal) && !refusal.empty(), "another asker is refused with why");
    expect(!desk.cancel(two, "g") && desk.standing(two, {}).empty(),
           "and neither calls it off nor hears of it");
    desk.report({.game = "g", .title = "G", .stage = InstallStage::Licence}, start);
    expect(desk.take(start + std::chrono::minutes{1}).empty(), "a licence waits for its answer");
    const auto late =
        desk.take(start + lan::InstallDesk::licencePatience + std::chrono::seconds{1});
    expect(late.size() == 1 && late[0].kind == Kind::Decline,
           "one nobody answers is declined, so the queue goes on");
    desk.report({.game = "g", .title = "G", .stage = InstallStage::Cancelled}, start);
    expect(desk.live().empty() && !desk.asked("g") && desk.standing(one, {}).size() == 1 &&
               desk.standing(one, {}).size() == 1,
           "an ended install is kept until its asker saw it");
    expect(desk.standing(one, {.games = {"g"}}).empty(), "and then let go");
}

/// What the two sides send is read back whole; what an older or broken one sends is not taken for
/// something else.
void installMessagesReadBack() {
    using namespace lan::wire;
    const std::vector<InstallStatus> sent{
        {.game = "a", .title = "A", .stage = InstallStage::Paused, .percent = 3, .note = "n"},
        {.game = "b", .title = "B", .stage = InstallStage::Finished}};
    expect(readInstalls(write(sent)) == sent, "installs read back");
    expect(!readInstalls("[") && !readLicenceAnswer("{}") &&
               must(readLicenceAnswer(write(LicenceAnswer{"a", true})), "an answer").accept,
           "a broken body is refused");
    expect(must(readInstallsSeen(write(InstallsSeen{{"a", "b"}})), "what was seen").games.size() ==
               2,
           "what was seen reads back");
    Listing listing;
    expect(write(listing).find("installs") == std::string::npos,
           "a listing without the revision does not name it");
    listing.installs = "r1";
    expect(must(readListing(write(listing)), "a listing").installs == "r1",
           "its revision reads back");
}

/// A bundle from another openSU names files inside their slots only.
void bundlesStayInTheirSlots() {
    using library::saves::SlotKind;
    const auto file = [](std::string path) {
        return save_sync::BundleFile{
            .kind = SlotKind::Memory, .path = std::move(path), .bytes = "x", .modified = {}};
    };
    const save_sync::SaveBundle saves{{file("slot/one.sav"), file("two.sav")}};
    const auto read = save_sync::readBundle(save_sync::write(saves));
    expect(read && read->hash() == saves.hash() && read->bytes() == 2,
           "a bundle reads back as written");
    for (const char* outside : {"../x", "a/../../x", "/etc/x", "a\\x", "c:x", "a//x", "./x"}) {
        expect(!save_sync::readBundle(save_sync::write(save_sync::SaveBundle{{file(outside)}})),
               "a path outside its slot is refused");
    }
    expect(!save_sync::readBundle(save_sync::write(save_sync::SaveBundle{{file("a"), file("a")}})),
           "and so are two files at one path");
    expect(!save_sync::readBundle("99\n{\"files\":[]}"), "and a header longer than the bundle");
}

/// The standing of `node`'s saves of `game` with its one sharing peer, once a look settles.
std::optional<save_sync::TargetSaves::Standing> standingOf(Node& node, const library::Game& game,
                                                           const std::string& player) {
    const std::vector<save_sync::TargetSaves> standings = node.sync.standings(game.id, player);
    if (standings.size() != 1) {
        return std::nullopt;
    }
    return standings.front().standing;
}

/// Looks at `game` on `node` until its saves stand as `expected` with the peer.
bool looksLike(Node& node, const library::Game& game, const std::string& player,
               save_sync::TargetSaves::Standing expected) {
    return waitFor([&node, &game, &player, expected] {
        if (node.sync.busy(game.id)) {
            return false;
        }
        node.sync.look(game, player);
        std::this_thread::sleep_for(std::chrono::milliseconds{50});
        return standingOf(node, game, player) == expected;
    });
}

/// Whether any file under `folder` holds exactly `bytes`.
bool holdsCopy(const fs::path& folder, const std::string& bytes) {
    std::error_code ec;
    for (fs::recursive_directory_iterator it{folder, ec}, end; !ec && it != end; it.increment(ec)) {
        if (it->is_regular_file() && readFile(it->path()) == bytes) {
            return true;
        }
    }
    return false;
}

// A guest's "Choose artwork": the host's loop sees what is wanted and picked and answers through
// the desk; a thumbnail reaches the guest only by its token.
void aGuestChoosesAHostsCover(const lan::LanNode& guest, lan::LanNode& host, const fs::path& dir) {
    const std::stop_token never;
    std::string error;
    lan::CoverDesk& desk = host.covers();
    const std::optional<lan::wire::CoverOffersAnswer> first =
        guest.coverOffers(never, host.id(), lan::wire::CoverAsk{"game-1", true}, error);
    expect(first && first->status == lan::wire::coversAsking && !first->complete,
           "the guest's first ask finds the listing under way");
    expect(desk.takeWanted() == "game-1", "and the host's loop hears which game is wanted");
    const fs::path thumb = dir / "offered-thumb.jpg";
    writeFile(thumb, "a thumbnail");
    const std::string token = lan::CoverDesk::tokenOf(thumb);
    desk.publish(
        lan::wire::CoverOffersAnswer{
            .game = "game-1",
            .status = std::string{lan::wire::coversListed},
            .complete = true,
            .offers = {{.id = 7, .width = 600, .height = 900, .thumb = token}}},
        {{token, thumb}});
    const std::optional<lan::wire::CoverOffersAnswer> listed =
        guest.coverOffers(never, host.id(), lan::wire::CoverAsk{"game-1", false}, error);
    expect(listed && listed->complete && listed->offers.size() == 1 && listed->offers[0].id == 7,
           "the next ask reads what the host offers");
    expect(!desk.takeWanted(), "without starting the listing again");
    expect(readFile(guest.offeredCover(never, host.id(), token)) == "a thumbnail",
           "a thumbnail comes over by its token");
    expect(guest.offeredCover(never, host.id(), std::string(token.size(), 'a')).empty(),
           "a token not offered gets nothing");
    expect(guest.pickCover(never, host.id(), lan::wire::CoverPick{"game-1", 7, {}}, error),
           "the host takes a pick");
    const std::vector<lan::wire::CoverPick> picks = desk.takePicks();
    expect(picks.size() == 1 && picks[0].cover == 7, "and its loop reads it");
    expect(guest.pickCover(never, host.id(),
                           lan::wire::CoverPick{"game-1", std::nullopt, "https://a.org/c.png"},
                           error),
           "the host takes a picture picked on the web");
    const std::vector<lan::wire::CoverPick> webPicks = desk.takePicks();
    expect(webPicks.size() == 1 && !webPicks[0].cover && webPicks[0].url == "https://a.org/c.png",
           "and reads its address");
    expect(!lan::wire::readCoverPick(R"({"game":"game-1","url":"file:///etc/passwd"})") &&
               !lan::wire::readCoverPick(R"({"game":"game-1","cover":7,"url":"https://a.org/c"})"),
           "a pick of a local file, or of an offer and an address at once, is refused");
    const auto choice = [&guest, &host, &never, &error] {
        return guest.coverOffers(never, host.id(), lan::wire::CoverAsk{"game-1", false}, error)
            ->choice;
    };
    expect(choice() == lan::wire::coversAsking, "the pick is under way until the host keeps it");
    desk.picked("game-1", std::string{lan::wire::coverKept});
    expect(choice() == lan::wire::coverKept, "the guest reads that it was kept");
    expect(guest.matchGame(never, host.id(), lan::wire::GameMatch{"game-1", "1245620", "A Ring"},
                           error),
           "the host takes a match");
    const std::vector<lan::wire::GameMatch> matches = desk.takeMatches();
    expect(matches.size() == 1 && matches[0].key == "1245620", "and its loop reads it");
}

void askedToPlayTogether(const lan::LanNode& guest, lan::LanNode& host) {
    using Clock = lan::NetplayAsks::Clock;
    const std::stop_token never;
    std::string error;
    const secrets::crypto::Bytes guestSalt(secrets::crypto::nonceBytes, 1);
    const secrets::crypto::Bytes hostSalt(secrets::crypto::nonceBytes, 2);
    const lan::wire::NetplayAsk ask{.console = "gba",
                                    .file = "link.gba",
                                    .title = "Link",
                                    .size = 1024,
                                    .sha256 = "abcd",
                                    .salt = guestSalt,
                                    .facts = {.coreRevision = "sha256:72bea0c51b68",
                                              .options = {{"mgba_frameskip", "1"}},
                                              .bios = "ee"},
                                    .clock = {.epochMs = 1793900000000, .utcOffset = -18000}};
    lan::wire::NetplayFacts same = ask.facts;
    expect(lan::netplayDifference(ask.facts, same).empty(), "the same facts agree");
    same.bios.clear();
    expect(lan::netplayDifference(ask.facts, same) == "it has a BIOS and you do not",
           "a BIOS on one side is named");
    expect(lan::netplayDifference(same, ask.facts) == "it has no BIOS and you do",
           "and the other way");
    same.bios = "ff";
    expect(lan::netplayDifference(ask.facts, same) == "its BIOS is not the same file as yours",
           "another BIOS is named");
    same = ask.facts;
    same.coreRevision = "sha256:aa";
    expect(lan::netplayDifference(ask.facts, same) == "its core is not the same build as yours",
           "another core's build is refused");
    library::roms::EmulatorEntry pinned;
    pinned.id = "mgba-core";
    pinned.libraries = library::roms::PinnedLibraries{.tag = "t", .sha256 = {std::string(64, 'a')}};
    lan::wire::NetplayFacts released = ask.facts;
    released.coreRevision = library::roms::coreBuildOf(&pinned, std::string(64, 'a'));
    same = ask.facts;
    same.coreRevision = library::roms::coreBuildOf(&pinned, std::string(64, 'c'));
    expect(lan::netplayDifference(released, same) == "its core is not the same build as yours",
           "a changed library of a pinned release is refused");
    same = ask.facts;
    same.options["mgba_frameskip"] = "2";
    expect(lan::netplayDifference(ask.facts, same) ==
               "its core option mgba_frameskip is 1, yours 2",
           "another value of an option is named");
    same.options = {{"mgba_solar", "on"}, {"mgba_frameskip", "1"}};
    expect(lan::netplayDifference(ask.facts, same) ==
               "its core option mgba_solar is not set, yours on",
           "an option set on one side is named");
    guest.netplay().handOver(host.id(), ask.sha256, "guest save");
    expect(guest.askNetplay(never, host.id(), ask, error), "the attic asks to play together");
    const std::optional<lan::NetplayAsks::Question> asked = host.netplay().question(Clock::now());
    expect(asked && asked->peer.id == guest.id() && asked->rom == ask, "the den's player is asked");
    const std::optional<lan::wire::NetplayVerdict> waiting =
        guest.netplayStatus(never, host.id(), ask.sha256, error);
    expect(waiting && waiting->verdict == "waiting", "the attic waits for the answer");
    expect(!guest.netplaySave(never, host.id(), ask.sha256, error),
           "the den hands over nothing before it allows");
    host.netplay().handOver(guest.id(), ask.sha256, "host save");
    host.netplay().accept(guest.id(), Clock::now());
    expect(!host.netplay().question(Clock::now()), "the den's player is asked no more");
    const std::optional<lan::wire::NetplayVerdict> starting =
        guest.netplayStatus(never, host.id(), ask.sha256, error);
    expect(starting && starting->verdict == "waiting", "the attic waits for the den's runner");
    const lan::NetplayAsks::Question late{.peer = {}, .rom = ask, .arrived = Clock::time_point{}};
    expect(late.clockAt(Clock::time_point{} + std::chrono::seconds{30}) ==
               lan::wire::NetplayClock{.epochMs = 1793900030000, .utcOffset = -18000},
           "the asker's clock runs on while the den's player answers");
    host.netplay().allow(guest.id(), 4000, hostSalt, 1793900030000, Clock::now());
    const std::optional<lan::wire::NetplayVerdict> allowed =
        guest.netplayStatus(never, host.id(), ask.sha256, error);
    expect(allowed && allowed->verdict == "allowed" && allowed->port == 4000 &&
               allowed->salt == hostSalt && allowed->clockMs == 1793900030000,
           "the attic hears it is allowed, with the port, the salt and the clock");
    expect(guest.netplaySave(never, host.id(), ask.sha256, error) == "host save",
           "the attic takes the den's save");
    expect(host.netplaySave(never, guest.id(), ask.sha256, error) == "guest save",
           "the den takes the attic's");
    expect(!host.netplaySave(never, guest.id(), ask.sha256, error), "each save is taken once");
    const auto guestKeys = guest.netplayKeys(host.id(), guestSalt, hostSalt, error);
    const auto hostKeys = host.netplayKeys(guest.id(), guestSalt, hostSalt, error);
    expect(guestKeys && hostKeys && guestKeys->host == hostKeys->host &&
               guestKeys->guest == hostKeys->guest && hostKeys->host != hostKeys->guest,
           "both derive the session's keys, one per sender");

    expect(guest.askNetplay(never, host.id(), ask, error), "asked again");
    host.netplay().decline(guest.id(), "it does not have this ROM", Clock::now());
    const std::optional<lan::wire::NetplayVerdict> declined =
        guest.netplayStatus(never, host.id(), ask.sha256, error);
    expect(declined && declined->verdict == "declined" &&
               declined->refusal == "it does not have this ROM",
           "a refusal says why");
}

/// A stand-in for what fumarole exports; no real account.
constexpr std::string_view standInLogin =
    R"({"account_name":"stand-in","steam_id":"1","refresh_token":"not-a-token"})";

/// The owner of asks for this openSU's store sign-ins, on a clock of its own: refused with
/// nothing to give, one ask at a time put to the player, the sign-in only in an allowed verdict and
/// read only then, collected once, lapsing after `askPatience`; and its verdict over the wire.
void loginAsksAreAnsweredOnce() {
    using namespace std::chrono_literals;
    using Clock = lan::LoginCopies::Clock;
    const Clock::time_point start{};
    std::string exported;
    int reads = 0;
    lan::LoginCopies logins{lan::LoginCopies::Source{
        .missing =
            [&exported](lan::wire::LoginStore) {
                return exported.empty() ? std::string{"it is not signed in to Steam"}
                                        : std::string{};
            },
        .exported = [&exported, &reads](lan::wire::LoginStore,
                                        std::string& why) -> std::optional<std::string> {
            ++reads;
            if (exported.empty()) {
                why = "it is not signed in to Steam";
                return std::nullopt;
            }
            return exported;
        }}};
    constexpr lan::wire::LoginStore steam = lan::wire::LoginStore::Steam;
    constexpr lan::wire::LoginStore gog = lan::wire::LoginStore::Gog;
    const lan::Peer attic{"attic", "Attic"};
    const lan::Peer den{"den", "Den"};
    std::string refusal;
    expect(!logins.ask(attic, steam, start, refusal) && refusal == "it is not signed in to Steam",
           "with no sign-in to give, an ask is refused, saying why");
    expect(!logins.question(start), "and the player is not asked");
    exported = standInLogin;
    expect(logins.ask(attic, steam, start, refusal), "signed in, the ask waits for the player");
    expect(logins.ask(attic, steam, start + 1s, refusal), "the same ask again keeps its place");
    expect(!logins.ask(den, steam, start + 1s, refusal) && refusal == "another " OPENSU_DISPLAY_NAME
                                                                      "'s ask waits for the player",
           "another " OPENSU_DISPLAY_NAME "'s ask waits its turn");
    expect((logins.question(start + 1s) == lan::LoginCopies::Question{attic, steam}),
           "the player is asked about the attic's");
    const std::optional<lan::wire::LoginVerdict> waiting =
        logins.status("attic", steam, start + 2s);
    expect(waiting && waiting->verdict == "waiting" && waiting->login.empty(),
           "the asker hears it waits, and gets nothing");
    expect(!logins.status("den", steam, start + 2s), "the den has no ask under way");
    expect(!logins.status("attic", gog, start + 2s) &&
               !logins.decide({attic, gog}, true, start + 2s),
           "nor has the attic one for another store");
    const int read = reads;
    expect(logins.decide({attic, steam}, true, start + 3s) && !logins.question(start + 3s),
           "the player allows it and the question goes");
    expect(reads == read, "the sign-in is not read when the player answers");
    const std::optional<lan::wire::LoginVerdict> allowed =
        logins.status("attic", steam, start + 4s);
    expect(allowed && allowed->verdict == "accepted" && allowed->login == standInLogin &&
               reads == read + 1,
           "the asker collects the sign-in, read as it does");
    expect(!logins.status("attic", steam, start + 5s), "once: the ask is then over");

    expect(logins.ask(den, steam, start + 6s, refusal) &&
               logins.decide({den, steam}, false, start + 7s),
           "the den asks and is declined");
    const std::optional<lan::wire::LoginVerdict> declined = logins.status("den", steam, start + 8s);
    expect(declined && declined->verdict == "declined" && declined->login.empty() &&
               declined->refusal.empty(),
           "a declined asker gets no sign-in");

    expect(logins.ask(attic, steam, start + 9s, refusal) &&
               logins.decide({attic, steam}, true, start + 10s),
           "the attic asks again and is allowed");
    exported.clear();
    const std::optional<lan::wire::LoginVerdict> unreadable =
        logins.status("attic", steam, start + 11s);
    expect(unreadable && unreadable->verdict == "declined" &&
               unreadable->refusal == "it is not signed in to Steam",
           "a sign-in gone since is declined with why");

    exported = standInLogin;
    const Clock::time_point later = start + 20s;
    expect(logins.ask(den, steam, later, refusal), "the den asks");
    const Clock::time_point past = later + lan::askPatience + 1s;
    expect(!logins.question(past) && !logins.status("den", steam, past) &&
               !logins.decide({den, steam}, true, past),
           "unanswered, it lapses after the patience");
    expect(logins.ask(attic, steam, past, refusal), "and another's ask is taken");
    expect(logins.ask(attic, gog, past + 1s, refusal) &&
               logins.question(past + 1s) == lan::LoginCopies::Question{attic, gog} &&
               !logins.status("attic", steam, past + 1s),
           "the attic's next ask replaces its own");

    const std::optional<lan::wire::LoginAsk> epic =
        lan::wire::readLoginAsk(lan::wire::write(lan::wire::LoginAsk{lan::wire::LoginStore::Epic}));
    expect(epic && epic->store == lan::wire::LoginStore::Epic, "an ask names its store");
    expect(!lan::wire::readLoginAsk("{}") && !lan::wire::readLoginAsk(R"({"store":"itch"})"),
           "one that names none is no ask");

    const std::optional<lan::wire::LoginVerdict> wired =
        lan::wire::readLoginVerdict(lan::wire::write(lan::wire::LoginVerdict{
            .verdict = "accepted", .login = std::string{standInLogin}, .refusal = {}}));
    expect(wired && wired->verdict == "accepted" && wired->login == standInLogin,
           "an accepted verdict carries the sign-in over the wire");
    expect(!lan::wire::readLoginVerdict(R"({"verdict":"accepted"})"),
           "an accepted one without a sign-in is not a verdict");
    const std::optional<lan::wire::LoginVerdict> why =
        lan::wire::readLoginVerdict(lan::wire::write(lan::wire::LoginVerdict{
            .verdict = "declined", .login = {}, .refusal = "its Steam sign-in cannot be read"}));
    expect(why && why->verdict == "declined" && why->refusal == "its Steam sign-in cannot be read",
           "a declined one carries why");
}

/// The guest asks the paired host for a store sign-in over the sealed LAN routes.
void signInComesOver(Node& guest, Node& host) {
    std::string error;
    using enum lan::wire::LoginStore;
    expect(!guest.node.copyLogin(std::stop_token{}, host.node.id(), Steam, error) &&
               error == "it is not signed in to Steam",
           "a host with no Steam sign-in refuses at once, saying why");
    {
        const std::lock_guard lock{host.mutex};
        host.login = standInLogin;
    }
    const auto ask = [&guest, &host](lan::wire::LoginStore store, bool allow, std::string& why) {
        std::optional<std::string> got;
        std::thread asker{[&] {
            got = guest.node.copyLogin(std::stop_token{}, host.node.id(), store, why);
        }};
        std::optional<lan::LoginCopies::Question> asking;
        expect(waitFor([&asking, &host, &guest, store] {
                   asking = host.node.loginQuestion();
                   return asking && asking->peer.id == guest.node.id() && asking->store == store;
               }),
               "the host's player is asked");
        expect(asking && host.node.answerLogin(*asking, allow), "and answers");
        asker.join();
        return got;
    };
    expect(!ask(Steam, false, error) && error == "its player declined",
           "declined, nothing comes over");
    expect(ask(Steam, true, error) == "steam" + std::string{standInLogin} &&
               ask(Epic, true, error) == "epic" + std::string{standInLogin},
           "allowed, the store's sign-in comes over");
}

void sharedSavesFollowThePlayer(const fs::path& root) {
    using Standing = save_sync::TargetSaves::Standing;
    Directory directory;
    Node host{root, "Den", directory};
    Node guest{root, "Attic", directory};
    const library::Game game = runnerGame();
    host.node.share({game}, {}, {});
    guest.node.share({game}, {}, {});
    host.sync.know({game}, runnerCatalog());
    guest.sync.know({game}, runnerCatalog());
    // One player's profile on both: the den's, which the attic copies.
    const std::string player = host.profiles.first().id;
    std::string error;
    const fs::path hostSave = host.saves / "profiles" / player / "gb" / "Test.srm";
    const fs::path guestSave = guest.saves / "profiles" / player / "gb" / "Test.srm";
    expect(waitFor([&guest] {
               return guest.node.sightings().size() == 1;
           }),
           "the two " OPENSU_DISPLAY_NAME "s"
           " find each other");
    expect(pairUp(guest, host, true) == GuestPairing::Phase::Paired, "they pair");
    signInComesOver(guest, host);

    writeFile(hostSave, "saved on the den");
    const std::string own = guest.profiles.first().id;
    const std::uint64_t unshared = guest.sync.prepare(game, own);
    expect(waitFor([&guest, unshared] {
               return guest.sync.prepared(unshared);
           }),
           "a launch as the attic's own profile is let go at once: it is linked with nothing");
    expect(!fs::exists(guestSave) && looksLike(guest, game, own, Standing::NotShared),
           "and nothing is taken from the den");

    const std::optional<std::vector<lan::wire::ListedProfile>> listed =
        guest.node.profilesOf(std::stop_token{}, host.node.id(), error);
    expect(listed && listed->size() == 1 && listed->front().id == player &&
               listed->front().name == "Player 1" && !listed->front().linked,
           "the attic lists the den's profile, not linked");
    expect(guest.node.askCopy(std::stop_token{}, host.node.id(), player, error),
           "the attic asks for a copy of it");
    const std::optional<lan::ProfileCopies::Question> asked = host.node.copyQuestion();
    expect(asked && asked->peer.id == guest.node.id() && asked->profile.id == player,
           "the den's player is asked");
    const std::optional<lan::wire::CopyVerdict> waiting =
        guest.node.copyStatus(std::stop_token{}, host.node.id(), player, error);
    expect(waiting && waiting->verdict == "waiting", "the attic waits for the answer");
    expect(host.node.answerCopy(guest.node.id(), player, true, error) &&
               host.profiles.linked(player, guest.node.id()),
           "the den's player allows it, and the den links its profile with the attic");
    const lan::wire::CopyVerdict allowed = test::need(
        guest.node.copyStatus(std::stop_token{}, host.node.id(), player, error), "a verdict");
    expect(allowed.verdict == "accepted" && allowed.profile.id == player &&
               allowed.profile.name == "Player 1",
           "the attic hears it is allowed, with the profile");
    expect(guest.profiles.adopt(profiles::Profile{.id = allowed.profile.id,
                                                  .name = allowed.profile.name,
                                                  .picture = allowed.profile.picture,
                                                  .links = {}},
                                host.node.id(), error) &&
               guest.profiles.linked(player, host.node.id()),
           "and keeps the copy, linked with the den");
    expect(guest.sync.sharing(game), "so the game's saves are shared");
    askedToPlayTogether(guest.node, host.node);
    aGuestChoosesAHostsCover(guest.node, host.node, host.state);
    expect(looksLike(guest, game, player, Standing::NewerThere), "the den's save is newer");
    const std::uint64_t ticket = guest.sync.prepare(game, player);
    expect(waitFor([&guest, ticket] {
               return guest.sync.prepared(ticket);
           }),
           "before the game starts here, its saves are synced");
    expect(readFile(guestSave) == "saved on the den",
           "a save made on the den is here before the game starts");
    expect(standingOf(guest, game, player) == Standing::InSync, "and both are in sync");

    writeFile(guestSave, "played in the attic");
    guest.sync.sync(game, player);
    expect(waitFor([&hostSave] {
               return readFile(hostSave) == "played in the attic";
           }),
           "a change here goes to the den after the game ends");
    expect(holdsCopy(host.state, "saved on the den"), "the den's save it replaced is backed up");
    expect(looksLike(guest, game, player, Standing::InSync) &&
               looksLike(host, game, player, Standing::InSync),
           "and both say they are in sync");

    writeFile(hostSave, "changed on the den");
    writeFile(guestSave, "changed in the attic");
    expect(looksLike(guest, game, player, Standing::Conflict) &&
               looksLike(host, game, player, Standing::Conflict),
           "a save changed on both sides is a conflict on both");
    guest.sync.sync(game, player);
    expect(looksLike(guest, game, player, Standing::Conflict) &&
               readFile(hostSave) == "changed on the den" &&
               readFile(guestSave) == "changed in the attic",
           "which a sync leaves alone");

    host.setBusy("Close mGBA first: it is running");
    guest.sync.keep(game, player, host.node.id(), false);
    expect(waitFor([&host, &game, &player] {
               const auto standings = host.sync.standings(game.id, player);
               return !host.sync.busy(game.id) && standings.size() == 1 &&
                      standings.front().standing == Standing::Failed &&
                      standings.front().problem.find("running") != std::string::npos;
           }),
           "keeping the attic's is refused on the den while its emulator runs");
    expect(readFile(hostSave) == "changed on the den", "and the den's save is untouched");

    host.setBusy({});
    host.sync.keep(game, player, guest.node.id(), true);
    expect(waitFor([&hostSave] {
               return readFile(hostSave) == "changed in the attic";
           }),
           "once it closed, the player there keeps the attic's");
    expect(holdsCopy(host.state, "changed on the den"), "the save it replaced is backed up");
    expect(looksLike(host, game, player, Standing::InSync) &&
               looksLike(guest, game, player, Standing::InSync),
           "and the two are in sync again");

    const std::string other =
        test::need(host.profiles.add("Ana", error), "a second profile on the den").id;
    writeFile(host.saves / "profiles" / other / "gb" / "Test.srm", "Ana's on the den");
    expect(looksLike(host, game, other, Standing::NotShared),
           "a profile of the den's not linked with the attic does not sync with it");

    expect(guest.node.unlink(std::stop_token{}, host.node.id(), player, error) &&
               !guest.profiles.linked(player, host.node.id()),
           "the attic unlinks the copy");
    expect(!host.profiles.linked(player, guest.node.id()) && guest.profiles.find(player) &&
               host.profiles.find(player),
           "the den is told and unlinks it too; both keep the profile");
    expect(looksLike(host, game, player, Standing::NotShared), "and its saves no longer sync");
}

/// The signed routes, asked directly of a listener.

/// `bytes` bytes that differ from one run to the next.
std::string noise(std::size_t bytes) {
    const secrets::crypto::Bytes random = secrets::crypto::randomBytes(bytes);
    return {random.begin(), random.end()};
}

library::Game romGame(const fs::path& file, const std::string& system, const std::string& title) {
    library::Game game;
    game.id = "rom:" + file.string();
    game.source = library::Source::Rom;
    game.sourceId = system;
    game.title = title;
    game.file = file;
    game.installed = true;
    return game;
}

/// The import of `id`, once it ended (done or failed).
lan::RomImport::Progress importEnded(Node& guest, const std::string& id) {
    std::optional<lan::RomImport::Progress> ended;
    waitFor([&] {
        for (const lan::RomImport::Progress& progress : guest.node.imports().progress()) {
            if (progress.id == id && (progress.state == lan::RomImport::State::Done ||
                                      progress.state == lan::RomImport::State::Failed)) {
                ended = progress;
                return true;
            }
        }
        return false;
    });
    return must(ended, "the import ends");
}

/// The game `title` of the listing as an import into `folder`.
lan::RomImport::Item itemOf(const std::vector<lan::wire::RomConsole>& consoles, Node& host,
                            const std::string& title, const fs::path& folder) {
    for (const lan::wire::RomConsole& console : consoles) {
        for (const lan::wire::RomGame& game : console.games) {
            if (game.title != title) {
                continue;
            }
            lan::RomImport::Item item{"rom:" + game.entry, host.node.id(), "Host",
                                      game.title,          console.system, {}};
            for (const lan::wire::RomFile& file : game.files) {
                item.files.push_back(lan::RomImport::File{
                    lan::wire::RomKind::Rom, game.root, file.path, file.bytes, folder, file.path});
            }
            return item;
        }
    }
    fail("the listing holds the game");
}

void romsComeOverInChunks(const fs::path& root) {
    Directory directory;
    Node host{root, "Rom host", directory};
    Node guest{root, "Rom guest", directory};
    expect(waitFor([&guest] {
               return guest.node.sightings().size() == 1;
           }),
           "the guest finds the host");
    expect(pairUp(guest, host, true) == GuestPairing::Phase::Paired, "the two pair");

    const fs::path roms = root / "host-roms";
    // Larger than two chunks, so it crosses in three.
    const std::string big = noise(static_cast<std::size_t>(lan::wire::romChunkBytes * 2 + 4321));
    writeFile(roms / "Game Boy" / "Big.gb", big);
    writeFile(roms / "PSX" / "Disc" / "Disc.cue", "FILE \"Disc.bin\" BINARY\n");
    writeFile(roms / "PSX" / "Disc" / "Disc.bin", noise(70000));
    for (int track = 0; track < 30; ++track) {
        writeFile(roms / "PSX" / "Disc" / "Tracks" / (std::to_string(track) + ".bin"),
                  noise(static_cast<std::size_t>(track) * 1000));
    }
    writeFile(roms / "Game Boy" / "Unlisted.gb", "not in the catalog");
    writeFile(root / "outside.txt", "private");
    const fs::path bios = root / "host-bios";
    writeFile(bios / "scph5501.bin", noise(512));
    host.node.shareRoms(lan::RomShelf::Contents{
        .roots = {roms},
        .games = {romGame(roms / "Game Boy" / "Big.gb", "gb", "Big"),
                  romGame(roms / "PSX" / "Disc" / "Disc.cue", "psx", "Disc")},
        .bios = {
            {"psx",
             {{"scph5501.bin", bios / "scph5501.bin"}, {"missing.bin", bios / "missing.bin"}}}}});

    std::string error;
    const std::vector<lan::wire::RomConsole> consoles =
        must(guest.node.romsOf(std::stop_token{}, host.node.id(), error),
             "the guest lists the host's ROMs")
            .consoles;
    expect(consoles.size() == 2, "a console per folder of games");
    const auto psx = std::ranges::find(consoles, "psx", &lan::wire::RomConsole::system);
    expect(psx != consoles.end() && psx->games.size() == 1 && psx->games[0].files.size() == 32 &&
               psx->games[0].entry == "PSX/Disc",
           "a game folder is listed with every file in it");
    expect(psx->games[0].id == "rom:" + (roms / "PSX" / "Disc" / "Disc.cue").string(),
           "with the host's catalog id, which Copy to this device finds it by");
    expect(psx->bios.size() == 1 && psx->bios[0].path == "scph5501.bin" &&
               psx->bios[0].bytes == 512,
           "the BIOS files the host has for the console are listed, and no others");

    const fs::path mine = root / "guest-roms";
    const lan::RomImport::Item disc = itemOf(consoles, host, "Disc", mine);
    lan::RomImport::Item bigItem = itemOf(consoles, host, "Big", mine);
    // A part already holding the start of the file, as a dropped connection leaves it.
    const fs::path part =
        guest.state / "lan-roms" / host.node.id() / "rom-0" / "Game Boy" / "Big.gb.part";
    writeFile(part, big.substr(0, static_cast<std::size_t>(lan::wire::romChunkBytes) + 99));
    guest.node.imports().add({disc, bigItem});
    const lan::RomImport::Progress discDone = importEnded(guest, disc.id);
    expect(discDone.state == lan::RomImport::State::Done && discDone.done == discDone.total,
           "the folder game arrives, all of it");
    for (const lan::RomImport::File& file : disc.files) {
        expect(readFile(mine / file.path) == readFile(roms / file.path),
               "each of its files is the host's, several coming at once");
    }
    const lan::RomImport::Progress bigDone = importEnded(guest, bigItem.id);
    expect(bigDone.state == lan::RomImport::State::Done && bigDone.done == big.size(),
           "the large ROM arrives, all of it");
    expect(readFile(mine / "Game Boy" / "Big.gb") == big,
           "it is the host's bytes, resumed from the part");
    expect(readFile(mine / "PSX" / "Disc" / "Disc.cue") ==
                   readFile(roms / "PSX" / "Disc" / "Disc.cue") &&
               readFile(mine / "PSX" / "Disc" / "Disc.bin") ==
                   readFile(roms / "PSX" / "Disc" / "Disc.bin"),
           "every file of the game folder is in the guest's folder");
    expect(!fs::exists(part), "the part is gone once the file is in place");

    // A part that does not hold the host's bytes fails the hash and is thrown away.
    writeFile(part, std::string(1000, 'x'));
    fs::remove(mine / "Game Boy" / "Big.gb");
    guest.node.imports().add({bigItem});
    const lan::RomImport::Progress damaged = importEnded(guest, bigItem.id);
    expect(damaged.state == lan::RomImport::State::Failed &&
               damaged.note.find("arrived different") != std::string::npos,
           "a file whose hash is not the host's is refused");
    expect(!fs::exists(part) && !fs::exists(mine / "Game Boy" / "Big.gb"), "nothing of it is kept");

    // The host leaves the LAN: the import waits, and goes on when it is back.
    directory.hear(host.node.id(), false);
    guest.node.imports().add({bigItem});
    expect(waitFor([&] {
               const auto all = guest.node.imports().progress();
               const auto it = std::ranges::find(all, bigItem.id, &lan::RomImport::Progress::id);
               return it != all.end() && it->state == lan::RomImport::State::Waiting;
           }),
           "an import waits while its host is away");
    directory.hear(host.node.id(), true);
    expect(importEnded(guest, bigItem.id).state == lan::RomImport::State::Done &&
               readFile(mine / "Game Boy" / "Big.gb") == big,
           "and arrives once the host is back");
}

/// A secret that cannot be cleared, as with no keyring to clear it from, does not keep a peer: it
/// is forgotten all the same, so the other openSU is told.
void installsComeOver(const fs::path& root) {
    Directory directory;
    Node host{root, "Install host", directory};
    Node guest{root, "Install guest", directory};
    expect(waitFor([&guest] {
               return guest.node.sightings().size() == 1;
           }),
           "the guest finds the install host");
    expect(pairUp(guest, host, true) == GuestPairing::Phase::Paired, "the two pair");

    const fs::path game = root / "host-games" / "Cave Story";
    const std::string program = noise(5000);
    writeFile(game / "Doukutsu.exe", program);
    writeFile(game / "data" / "Stage.pbm", noise(900));
    writeFile(game / "run.sh", "#!/bin/sh\n");
    fs::permissions(game / "run.sh", fs::perms::owner_exec, fs::perm_options::add);
    writeFile(root / "private.txt", "private");
    fs::create_symlink(root / "private.txt", game / "leak.txt");
    library::Game cave;
    cave.id = "own:cave";
    cave.source = library::Source::Own;
    cave.sourceId = "cave";
    cave.title = "Cave Story";
    cave.installed = true;
    cave.installFolder = game;
    library::Game picked = cave;
    picked.id = "own:picked";
    picked.installFolder.clear();
    host.node.shareRoms(lan::RomShelf::Contents{.roots = {}, .games = {cave, picked}, .bios = {}});

    std::string error;
    const lan::wire::Shelf shelf = must(guest.node.romsOf(std::stop_token{}, host.node.id(), error),
                                        "the guest lists the host's installs");
    expect(shelf.installs.size() == 1 && shelf.installs[0].id == "own:cave" &&
               shelf.installs[0].store == "own" && shelf.installs[0].folder == "Cave Story" &&
               !shelf.installs[0].platform.empty(),
           "a game with a folder of its own is listed, by id, store, platform and folder name");
    const std::vector<lan::wire::InstallCopy> installs =
        must(guest.node.installsOf(std::stop_token{}, host.node.id(), error),
             "the guest lists the installs without the ROMs");
    expect(installs.size() == 1 && installs[0].id == "own:cave", "the same ones");
    const std::vector<lan::wire::RomFile> files =
        must(guest.node.installFilesOf(std::stop_token{}, host.node.id(), "own:cave", error),
             "the guest asks for its files");
    const auto named = [&files](std::string_view path) {
        return std::ranges::find(files, path, &lan::wire::RomFile::path);
    };
    expect(files.size() == 3 && named("data/Stage.pbm") != files.end() &&
               named("run.sh") != files.end() && named("Doukutsu.exe") != files.end(),
           "every file of the folder is listed");
#if !defined(_WIN32)
    // Windows' files carry no execute bit to tell.
    expect(named("run.sh")->executable && !named("Doukutsu.exe")->executable,
           "each with whether it runs");
#endif
    expect(named("leak.txt") == files.end(), "a link out of the folder is not listed");
    expect(!guest.node.installFilesOf(std::stop_token{}, host.node.id(), "own:picked", error),
           "a game without a folder of its own lists no files");

    const fs::path mine = root / "guest-games";
    lan::RomImport::Item copy{"copy:cave", host.node.id(), "Host", "Cave Story", "own", {}};
    for (const lan::wire::RomFile& file : files) {
        copy.files.push_back(lan::RomImport::File{lan::wire::RomKind::Install, 0,
                                                  "own:cave/" + file.path, file.bytes, mine,
                                                  "Cave Story/" + file.path, file.executable});
    }
    guest.node.imports().add({copy});
    expect(importEnded(guest, copy.id).state == lan::RomImport::State::Done &&
               readFile(mine / "Cave Story" / "Doukutsu.exe") == program,
           "the install's files arrive in the guest's folder");

    lan::RomShelf asked;
    asked.share(lan::RomShelf::Contents{.roots = {}, .games = {cave}, .bios = {}});
    (void)asked.listing();
    const std::optional<lan::wire::RomFacts> facts = asked.factsOf(
        lan::wire::RomAsk{lan::wire::RomKind::Install, 0, "own:cave/data/Stage.pbm", 0, 0});
    expect(facts && facts->bytes == 900 && facts->sha256.size() == 64,
           "a small file's hash comes with its size the first time it is asked about");

    lan::RomImport::Item leak{"copy:leak", host.node.id(), "Host", "Cave Story", "own", {}};
    leak.files.push_back(lan::RomImport::File{lan::wire::RomKind::Install, 0, "own:cave/leak.txt",
                                              7, mine, "leak.txt"});
    guest.node.imports().add({leak});
    expect(importEnded(guest, leak.id).state == lan::RomImport::State::Failed &&
               !fs::exists(mine / "leak.txt"),
           "a link out of the install is refused when asked for by name");

    writeFile(root / "levels" / "one.json", "first level");
    writeFile(root / "levels" / "private.json", "private");
    const lan::wire::Given given = host.node.shelf().give(
        "own:cave", root / "levels", {"one.json", "gone.json", "../private.txt"});
    expect(given.files == 1 && given.bytes == 11, "only files that are there are given");
    const auto take = [&](const std::string& path, const std::string& id) {
        lan::RomImport::Item item{id, host.node.id(), "Host", "Cave Story", {}, {}};
        item.files.push_back(lan::RomImport::File{lan::wire::RomKind::Install, 0,
                                                  given.id + "/" + path, 11, mine, "given/" + path,
                                                  false, true});
        guest.node.imports().add({item});
        return importEnded(guest, id).state;
    };
    expect(take("one.json", "given:1") == lan::RomImport::State::Done &&
               readFile(mine / "given" / "one.json") == "first level",
           "a given file arrives");
    expect(take("private.json", "given:2") == lan::RomImport::State::Failed,
           "its neighbour in the folder does not");
    writeFile(root / "levels" / "one.json", "other level");
    expect(take("one.json", "given:3") == lan::RomImport::State::Done &&
               readFile(mine / "given" / "one.json") == "other level",
           "a file changed there replaces the one here");
    host.node.shelf().giveNoMore("own:cave");
    expect(take("one.json", "given:4") == lan::RomImport::State::Failed,
           "nothing is given once the game is over");
}

void oneNodePerProfileJoinsTheLan(const fs::path& root) {
    Directory directory;
    const Node first{root / "one-home", "Home", directory};
    {
        const Node second{root / "one-home", "Home", directory};
        expect(first.node.status().problem.empty() && first.node.status().port != 0,
               "the first openSU on a profile joins the LAN");
        expect(!second.node.status().problem.empty() && second.node.status().port == 0 &&
                   second.node.sightings().empty(),
               "a second openSU on the same profile neither listens nor announces");
    }
    const Node later{root / "one-home", "Home", directory};
    expect(!later.node.status().problem.empty(),
           "the profile stays taken while the first openSU runs");
}

void aStuckSecretDoesNotKeepAPeer(const fs::path& root) {
    const fs::path kept = root / "stuck" / "secrets";
    lan::PeerBook book{root / "stuck" / "lan.json", secrets::SecretStore{kept, false}};
    std::string error;
    const std::string id(32, 'a');
    expect(book.remember(lan::Peer{id, "Peer"},
                         secrets::crypto::randomBytes(secrets::crypto::keyBytes), error),
           "a peer is kept");
    const lan::PeerBook copy{root / "stuck" / "lan.json",
                             secrets::SecretStore{root / "stuck" / "elsewhere", false}};
    expect(book.provesItself() && !copy.provesItself(),
           "a copy of the book without its secrets cannot prove itself");
    fs::permissions(kept, fs::perms::owner_write, fs::perm_options::remove);
    const bool forgotten = book.forget(id, error);
    fs::permissions(kept, fs::perms::owner_write, fs::perm_options::add);
    expect(forgotten && !book.find(id) && !book.secretOf(id),
           "a peer whose secret cannot be cleared is still forgotten");
}

void theListingSaysSinceWhenAGameRuns() {
    lan::SharedLibrary library;
    library.share({installedGame("own:1", "Shared game", {})}, {}, {});
    const auto seconds = [] {
        return std::chrono::duration_cast<std::chrono::seconds>(
                   std::chrono::system_clock::now().time_since_epoch())
            .count();
    };
    const std::int64_t before = seconds();
    library.playing("own:1", {.profiles = {"ana"}});
    const std::int64_t since = library.listing().games.front().since;
    expect(since >= before && since <= seconds(), "a game starting is listed as started now");
    library.playing("own:1", {.profiles = {"ana", "ben"}});
    expect(library.listing().games.front().since == since,
           "a seat taken in it keeps when it started");
    library.playing({}, {});
    expect(library.listing().games.front().since == 0, "a game that ended says nothing");
}

void signedRequestsAreCheckedOnce(const fs::path& root) {
    lan::PeerBook book{root / "signed" / "lan.json",
                       secrets::SecretStore{root / "signed" / "secrets", false}};
    lan::HostPairing pairing{book.id()};
    lan::SharedLibrary library;
    library.share({installedGame("own:1", "Shared game", {})}, {}, {"own:1", "own:gone"});
    lan::RomShelf shelf;
    const net::WebClient web;
    profiles::ProfileBook profiles{root / "signed" / "profiles.json"};
    lan::ProfileCopies copies{profiles};
    lan::LoginCopies logins{{}};
    save_sync::SaveSync saves{save_sync::SaveSync::Setup{
        .versionsFile = root / "signed" / "save-sync.json",
        .backups = root / "signed",
        .staging = root / "signed" / "incoming",
        .runnerSaves = root / "signed" / "saves",
        .inUse =
            [](const library::Game&, const library::saves::EmulatorSaves&) {
                return std::string{};
            },
        .changed =
            [] {
            },
        .seatOf =
            [&profiles](const std::string& profile) {
                return profiles.seatOf(profile);
            }}};
    lan::NetplayAsks netplay;
    lan::CoverDesk covers;
    lan::InstallShelf installable;
    lan::InstallDesk installs;
    lan::LanListener listener{lan::LanListener::Sources{.book = book,
                                                        .pairing = pairing,
                                                        .library = library,
                                                        .saves = saves,
                                                        .profiles = profiles,
                                                        .copies = copies,
                                                        .logins = logins,
                                                        .netplay = netplay,
                                                        .roms = shelf,
                                                        .covers = covers,
                                                        .installable = installable,
                                                        .installs = installs,
                                                        .name =
                                                            [] {
                                                                return std::string{"Host"};
                                                            },
                                                        .paired = {},
                                                        .unpaired =
                                                            [](const lan::Peer&) {
                                                            },
                                                        .play = {},
                                                        .playStatus = {},
                                                        .close = {},
                                                        .invited = {},
                                                        .portInvited = {},
                                                        .joinAsked = {},
                                                        .joinAnswered = {},
                                                        .launchAsked = {},
                                                        .launchAnswered = {},
                                                        .fileAsked = {},
                                                        .fileStepped = {},
                                                        .libraryNews = {},
                                                        .batteryLow = {},
                                                        .frameGenModules = {},
                                                        .heard = {}},
                              0};
    const secrets::crypto::Bytes secret = secrets::crypto::randomBytes(secrets::crypto::keyBytes);
    const std::string peer = secrets::hexText(secrets::crypto::randomBytes(lan::peerIdBytes));
    std::string error;
    expect(book.remember(lan::Peer{peer, "Guest"}, secret, error), "the guest is paired");

    const auto request = [&peer](const secrets::crypto::Bytes& key, std::int64_t time,
                                 const std::string& nonce) {
        lucent::http::Request asked{"GET", "/lan/library", {}, {}};
        asked.headers = {{std::string{lan::peerHeader}, peer},
                         {std::string{lan::timeHeader}, std::to_string(time)},
                         {std::string{lan::nonceHeader}, nonce},
                         {std::string{lan::signatureHeader},
                          lan::requestSignature(
                              key, lan::RequestFacts{"GET", "/lan/library", time, nonce, {}})}};
        return asked;
    };
    const std::int64_t now = lan::unixSeconds(std::chrono::system_clock::now());
    const std::string nonce =
        secrets::hexText(secrets::crypto::randomBytes(secrets::crypto::nonceBytes));

    const lucent::http::Response answer = listener.handle(request(secret, now, nonce));
    expect(answer.status == 200, "a signed request is answered");
    expect(answer.body.find("Shared game") == std::string::npos,
           "the answer does not cross the LAN in clear");
    const lan::RequestFacts facts{"GET", "/lan/library", now, nonce, {}};
    const secrets::crypto::Bytes other = secrets::crypto::randomBytes(secrets::crypto::keyBytes);
    expect(!lan::openBody(other, facts, lan::Direction::Answer, 200, answer.body),
           "it opens with no other secret");
    const std::string otherNonce =
        secrets::hexText(secrets::crypto::randomBytes(secrets::crypto::nonceBytes));
    const lan::RequestFacts otherRequest{"GET", "/lan/library", now, otherNonce, {}};
    expect(!lan::openBody(secret, otherRequest, lan::Direction::Answer, 200, answer.body),
           "nor as the answer to another request");
    const auto opened = lan::openBody(secret, facts, lan::Direction::Answer, 200, answer.body);
    const auto listing = opened ? lan::wire::readListing(*opened) : std::nullopt;
    expect(listing && listing->home == std::vector<std::string>{"own:1"},
           "the listing says which listed games are on Home, in its order");
    expect(listing && listing->games.size() == 1 && listing->games.front().title == "Shared game",
           "sealed with the pairing's secret for this request, it holds the shared listing");
    lan::wire::ListedGame seated;
    seated.id = "game";
    seated.title = "Seated game";
    seated.seats = {.profiles = {"profile"},
                    .devices = {{.id = "deck", .name = "Deck"}, {.id = "mac", .name = "Mac"}},
                    .atHost = true,
                    .full = true};
    seated.since = 1'800'000'000;
    const auto seats = lan::wire::readListing(lan::wire::write(lan::wire::Listing{{seated}}));
    expect(seats && seats->games.front().seats == seated.seats,
           "a running game's listing says who plays it, on which devices, and whether it is full");
    const library::Game onMac =
        lan::remoteVersions(lan::Peer{"desk", "Desk"}, seated, {}, {}, std::nullopt, "mac").front();
    expect(onMac.seats ==
               library::HostSeats{.on = {"Deck"}, .there = true, .here = true, .full = true},
           "a device finds itself among them");
    expect(seats && seats->games.front().since == 1'800'000'000, "and since when");
    seated.since = 0;
    seated.platform = "PlayStation";
    seated.source = "rom";
    seated.options = {"DuckStation", "SwanStation"};
    seated.runner = "DuckStation";
    const lan::wire::Listing ways{
        .games = {seated}, .hosting = "it does not run inside Gamescope", .home = {"game"}};
    expect(lan::wire::readListing(lan::wire::write(ways)) == ways,
           "a listing carries each game's platform, source, ways and runner, and why it cannot "
           "stream");
    const std::vector<library::Game> versions =
        lan::remoteVersions(lan::Peer{"desk", "Desk"}, seated, {}, ways.hosting, 3);
    expect(versions.size() == 2 && versions[0].remote.option == "DuckStation" &&
               versions[1].remote.option == "SwanStation" && versions[0].id != versions[1].id &&
               versions[0].sourceId == "game" && versions[0].remote.platform == "PlayStation",
           "each way to launch a listed game is a version of its own");
    expect(versions[0].remote.home == 3 && versions[1].remote.runner == "DuckStation",
           "each knows its place on that " OPENSU_DISPLAY_NAME
           "'s Home and what plays it there by default");
    expect(versions[0].unavailable == "Desk cannot stream it: it does not run inside Gamescope",
           "a host that cannot stream says why on each version");

    expect(listener.handle(request(secret, now, nonce)).status == 403, "a repeat is refused");
    const std::string fresh =
        secrets::hexText(secrets::crypto::randomBytes(secrets::crypto::nonceBytes));
    expect(listener.handle(request(secret, now - 3600, fresh)).status == 403,
           "a request an hour late is refused");
    const std::string another =
        secrets::hexText(secrets::crypto::randomBytes(secrets::crypto::nonceBytes));
    expect(listener.handle(request(other, now, another)).status == 403,
           "a request signed with another secret is refused");
    expect(listener.handle(lucent::http::Request{"GET", "/lan/library", {}, {}}).status == 403,
           "an unsigned one too");
    expect(listener.handle(lucent::http::Request{"GET", "/lan/cover/../../etc", {}, {}}).status ==
               403,
           "a cover is for paired peers only");

    // A body signed but not sealed for the host, as a peer that never had the secret could not
    // send, is refused before it is read.
    const std::string plain = R"({"system":"gb","game":"Test"})";
    const std::string fresher =
        secrets::hexText(secrets::crypto::randomBytes(secrets::crypto::nonceBytes));
    lucent::http::Request unsealed{"POST", std::string{lan::wire::saveStatusRoute}, {}, plain};
    unsealed.headers = {
        {std::string{lan::peerHeader}, peer},
        {std::string{lan::timeHeader}, std::to_string(now)},
        {std::string{lan::nonceHeader}, fresher},
        {std::string{lan::signatureHeader},
         lan::requestSignature(
             secret, lan::RequestFacts{"POST", lan::wire::saveStatusRoute, now, fresher, plain})}};
    expect(listener.handle(unsealed).status == 403, "a body that does not open is refused");

    // ROM routes read only the files the shelf lists.
    const fs::path roms = root / "signed" / "roms";
    writeFile(roms / "NES" / "Listed.nes", "listed bytes");
    writeFile(roms / "NES" / "Unlisted.nes", "unlisted bytes");
    writeFile(root / "signed" / "secret.txt", "private");
    shelf.share(
        lan::RomShelf::Contents{.roots = {roms},
                                .games = {romGame(roms / "NES" / "Listed.nes", "nes", "Listed")},
                                .bios = {}});
    const auto chunk = [&](const std::string& path) {
        const std::string route{lan::wire::romChunkRoute};
        const std::string body =
            lan::wire::write(lan::wire::RomAsk{lan::wire::RomKind::Rom, 0, path, 0, 0});
        const std::string asked =
            secrets::hexText(secrets::crypto::randomBytes(secrets::crypto::nonceBytes));
        const lan::RequestFacts sent{"POST", route, now, asked, {}};
        const std::string sealed = lan::sealBody(secret, sent, lan::Direction::Request, 0, body);
        lucent::http::Request post{"POST", route, {}, sealed};
        post.headers = {
            {std::string{lan::peerHeader}, peer},
            {std::string{lan::timeHeader}, std::to_string(now)},
            {std::string{lan::nonceHeader}, asked},
            {std::string{lan::signatureHeader},
             lan::requestSignature(secret, lan::RequestFacts{"POST", route, now, asked, sealed})}};
        const lucent::http::Response answered = listener.handle(post);
        return std::pair{answered.status, lan::openBody(secret, sent, lan::Direction::Answer,
                                                        answered.status, answered.body)
                                              .value_or("")};
    };
    const auto listed = chunk("NES/Listed.nes");
    expect(listed.first == 200 && listed.second == "listed bytes", "a listed ROM is sent");
    expect(listed.second.size() < lan::wire::romChunkBytes, "in one chunk when it fits");
    expect(chunk("NES/Unlisted.nes").first == 403, "a file the catalog does not list is refused");
    expect(chunk("../secret.txt").first == 403, "a path out of the ROM folder is refused");
    expect(chunk("NES/../../secret.txt").first == 403, "however it is spelled");
}

void bothSidesDeriveOneSecret() {
    const secrets::crypto::KeyPair guest;
    const secrets::crypto::KeyPair host;
    const lan::PairingTranscript transcript{
        .guestId = "g",
        .hostId = "h",
        .guestKey = guest.publicKey(),
        .guestNonce = secrets::crypto::randomBytes(secrets::crypto::nonceBytes),
        .hostKey = host.publicKey(),
        .hostNonce = secrets::crypto::randomBytes(secrets::crypto::nonceBytes)};
    const secrets::crypto::Bytes guestShared = must(guest.agree(host.publicKey()), "X25519 agrees");
    const secrets::crypto::Bytes hostShared = must(host.agree(guest.publicKey()), "X25519 agrees");
    expect(guestShared == hostShared, "both ends agree on one secret");
    expect(lan::pairingSecret(guestShared, transcript) ==
               lan::pairingSecret(hostShared, transcript),
           "both keep the same secret");
    const std::string code = lan::pairingCode(transcript);
    expect(code.size() == 7 && code[3] == ' ' &&
               std::ranges::count_if(code,
                                     [](char c) {
                                         return c >= '0' && c <= '9';
                                     }) == 6,
           "a code is two groups of three digits");

    lan::HostPairing pairing{"h"};
    const secrets::crypto::Bytes nonce = secrets::crypto::randomBytes(secrets::crypto::nonceBytes);
    const auto at = lan::HostPairing::Clock::now();
    std::string refusal;
    expect(pairing
               .begin(lan::Peer{"g", "Guest"}, lan::pairingCommitment(guest.publicKey(), nonce), at,
                      refusal)
               .has_value(),
           "a guest's commitment is answered");
    const secrets::crypto::KeyPair swapped;
    expect(!pairing.begin(lan::Peer{"x", "Other"},
                          lan::pairingCommitment(swapped.publicKey(), nonce), at, refusal),
           "one pairing at a time");
    expect(!pairing.reveal("g", swapped.publicKey(), nonce, at, refusal),
           "a key other than the one committed to is refused");
    expect(!pairing.question(at), "and nothing is asked of the player");
    expect(!pairing.reveal("g", guest.publicKey(), nonce, at, refusal),
           "a refused reveal ends that pairing");
    expect(!pairing.begin(lan::Peer{"g", "Guest"}, lan::pairingCommitment(guest.publicKey(), nonce),
                          at, refusal),
           "a new offer waits out the spacing, so a man in the middle cannot grind codes");
    const auto later = at + lan::offerSpacing;
    expect(pairing.begin(lan::Peer{"g", "Guest"}, lan::pairingCommitment(guest.publicKey(), nonce),
                         later, refusal)
                   .has_value() &&
               pairing.reveal("g", guest.publicKey(), nonce, later, refusal) &&
               pairing.question(later).has_value(),
           "asked again after it and revealed as committed, the player is asked");
    expect(pairing.decide("g", lan::Verdict::Declined, later), "the player's answer is taken");
    expect(pairing
               .begin(lan::Peer{"x", "Other"}, lan::pairingCommitment(swapped.publicKey(), nonce),
                      later, refusal)
               .has_value(),
           "once the player answered, the next guest may ask at once");
    expect(!pairing.question(later + lan::patience + std::chrono::seconds{1}),
           "a pairing past its time lapses");

    const auto acceptedBy = [&](const lan::HostPairing::Keep& keep) {
        lan::HostPairing accepting{"h"};
        expect(accepting
                       .begin(lan::Peer{"g", "Guest"},
                              lan::pairingCommitment(guest.publicKey(), nonce), at, refusal)
                       .has_value() &&
                   accepting.reveal("g", guest.publicKey(), nonce, at, refusal) &&
                   accepting.decide("g", lan::Verdict::Accepted, at),
               "the player accepts");
        const std::optional<lan::HostPairing::Status> heard = accepting.status("g", at, keep);
        expect(!accepting.status("g", at, keep), "once collected, the pairing is over");
        return must(heard, "the guest's poll collects the verdict").verdict;
    };
    int kept = 0;
    expect(acceptedBy([&kept](const lan::Peer& peer, const secrets::crypto::Bytes& /*secret*/) {
               kept += peer.id == "g" ? 1 : 0;
               return true;
           }) == lan::Verdict::Accepted &&
               kept == 1,
           "an accepted guest is kept as its poll collects the verdict, and only once");
    expect(acceptedBy([](const lan::Peer& /*peer*/, const secrets::crypto::Bytes& /*secret*/) {
               return false;
           }) == lan::Verdict::Declined,
           "a guest the book cannot keep is told it was declined");
}

/// Two openSUs of one name announced and found through this system's own DNS-SD daemon, as
/// the product finds them, pair and list each other's games.
void systemDiscoveryPairs(const fs::path& root) {
    Node host{root / "host", "System twin", lan::startDiscovery};
    Node guest{root / "guest", "System twin", lan::startDiscovery};
    std::printf("host: %s\nguest: %s\n", host.node.status().problem.c_str(),
                guest.node.status().problem.c_str());
    expect(host.node.status().problem.empty() && guest.node.status().problem.empty(),
           "both are announced");
    expect(waitFor([&] {
               return host.node.status().name != guest.node.status().name;
           }),
           "the later one is announced under the daemon's next name");
    host.node.share({installedGame("own:1", "Announced game", {})}, {}, {});
    const auto sees = [](const Node& node, const std::string& id) {
        const std::vector<lan::Sighting> seen = node.node.sightings();
        return std::ranges::find(seen, id, &lan::Sighting::id) != seen.end();
    };
    expect(waitFor([&] {
               return sees(guest, host.node.id()) && sees(host, guest.node.id());
           }),
           "each finds the other through the daemon");
    for (const lan::Sighting& sighting : guest.node.sightings()) {
        std::printf("the guest sees %s at %s:%u\n", sighting.name.c_str(), sighting.address.c_str(),
                    static_cast<unsigned>(sighting.port));
    }
    expect(pairUp(guest, host, true) == GuestPairing::Phase::Paired,
           "they pair at the address the daemon resolved");
    expect(waitFor([&guest] {
               return guest.remote->games().size() == 1;
           }),
           "the guest lists the host's game");
}

void anOfflineHostStaysListed(const fs::path& scratch) {
    const fs::path file = scratch / "lan-library.json";
    const lan::Peer host{"host", "Den"};
    const lan::Peer other{"other", "Loft"};
    lan::RemoteLibrary library{file};
    const lan::wire::ListedGame listed{.id = "g", .title = "Game", .cover = {}};
    const auto answered = [&](std::set<std::string> hosts) {
        return lan::RemoteLibrary::Answers{lan::remoteVersions(host, listed, {}, {}, std::nullopt),
                                           std::move(hosts)};
    };
    expect(library.update(answered({host.id}), {host, other}), "a host lists");
    expect(library.update({}, {host, other}) && library.games().size() == 1 &&
               !library.games().front().hostOnline,
           "a host gone quiet stays, offline");
    lan::RemoteLibrary restarted{file};
    expect(restarted.games().size() == 1 && restarted.games().front().title == "Game" &&
               !restarted.games().front().hostOnline,
           "the listing survives a restart, offline until the host answers");
    expect(restarted.update(answered({host.id}), {host}) && restarted.games().front().hostOnline,
           "the host answers and is online");
    expect(restarted.update({{}, {host.id}}, {host, other}) && restarted.games().empty(),
           "a host that answers with no games has none listed");
    expect(restarted.update(answered({host.id}), {host}) && restarted.games().size() == 1,
           "and lists them again once it shares them");
    expect(restarted.update({}, {other}) && restarted.games().empty(),
           "a forgotten host's games leave");
}

void aMovedCacheKeepsItsCovers(const fs::path& scratch) {
    const fs::path before = scratch / "cache-before";
    const fs::path after = scratch / "cache-after";
    const lan::Peer host{"host", "Den"};
    const lan::wire::ListedGame listed{.id = "g", .title = "Game", .cover = {}};
    fs::create_directories(before);
    {
        lan::RemoteLibrary library{before / "lan-library.json"};
        expect(library.update({lan::remoteVersions(host, listed,
                                                   {.cover = before / "lan" / "host" / "c.png",
                                                    .icon = before / "lan" / "host" / "i.png",
                                                    .wide = before / "lan" / "host" / "w.png",
                                                    .logo = before / "lan" / "host" / "l.png"},
                                                   {}, std::nullopt),
                               {host.id}},
                              {host}),
               "a host lists a game with a cached cover");
    }
    fs::rename(before, after);
    const lan::RemoteLibrary moved{after / "lan-library.json"};
    expect(moved.games().size() == 1 &&
               moved.games().front().artwork == after / "lan" / "host" / "c.png" &&
               moved.games().front().icon == after / "lan" / "host" / "i.png" &&
               moved.games().front().artworkWide == after / "lan" / "host" / "w.png" &&
               moved.games().front().logo == after / "lan" / "host" / "l.png",
           "after the cache folder moves, the listing's pictures are in their new place");
}

} // namespace

int main(int argc, char** argv) try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "lan-node"};
    if (argc > 1 && std::string_view{argv[1]} == "--system-discovery") {
        systemDiscoveryPairs(scratch.path());
        std::printf("lan_node: two " OPENSU_DISPLAY_NAME "s"
                    " paired through the system's DNS-SD\n");
        return 0;
    }
    bothSidesDeriveOneSecret();
    loginAsksAreAnsweredOnce();
    theListingSaysSinceWhenAGameRuns();
    signedRequestsAreCheckedOnce(scratch.path());
    aStuckSecretDoesNotKeepAPeer(scratch.path());
    oneNodePerProfileJoinsTheLan(scratch.path());
    pairedNodesListEachOthersGames(scratch.path());
    anOfflineHostStaysListed(scratch.path());
    aMovedCacheKeepsItsCovers(scratch.path());
    bundlesStayInTheirSlots();
    sharedSavesFollowThePlayer(scratch.path());
    romsComeOverInChunks(scratch.path());
    installsComeOver(scratch.path());
    installMessagesReadBack();
    theInstallDeskKeepsWhoAsked();
    gamesAreInstalledOnAPairedOne(scratch.path());
    std::printf("lan_node: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
