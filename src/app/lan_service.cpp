#include "lan_service.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

#include "gpu2d/ui/screen.hpp"
#include "ui/message_text.hpp"

#include "installs.hpp"
#include "lan/dns_sd.hpp"
#include "lucent/log.h"
#include "secrets/secret.hpp"
#include "ui/progress_screen.hpp"

namespace opensu::app {
namespace {

using Phase = lan::GuestPairing::Phase;

constexpr std::string_view cardId = "lan-pairing";
/// How often how LAN stands is looked at.
constexpr std::chrono::seconds lookEvery{1};

} // namespace

LanService::LanService(Places places, Preferences& preferences, gpu2d::ui::Navigator& navigator,
                       audio::SdlSoundPlayer& sounds, std::shared_ptr<lan::RemoteLibrary> remote,
                       bool active, Hooks hooks)
    : places_{std::move(places)}, preferences_{preferences}, navigator_{navigator}, sounds_{sounds},
      remote_{std::move(remote)}, hooks_{std::move(hooks)} {
    if (active) {
        start();
    } else {
        remote_->replace({});
    }
}

LanService::~LanService() {
    stopAskers();
    door_->close();
    node_.reset();
}

void LanService::stopAskers() {
    for (std::jthread* asker : {&asker_, &romAsker_, &installAsker_, &peerAsker_, &coverAsker_}) {
        if (asker->joinable()) {
            asker->request_stop();
            asker->join();
        }
    }
}

std::string LanService::name() const {
    const std::string& chosen = preferences_.values().lanName;
    return lan::shownName(chosen.empty() ? lan::machineName() : chosen);
}

void LanService::setActive(bool on) {
    if (on == (node_ != nullptr)) {
        return;
    }
    if (on) {
        start();
    } else {
        stop();
        lucent::info("lan", "LAN is off");
    }
}

void LanService::rename() {
    if (node_ == nullptr) {
        return;
    }
    stop();
    start();
}

void LanService::start() {
    if (places_.bookIsCopy && !lan::PeerBook{places_.bookFile, places_.secrets}.provesItself()) {
        lucent::info("lan", "this hidden run stays off the LAN: it has the player's paired openSUs "
                            "but not their secrets");
        return;
    }
    lan::RomImport::Setup roms = places_.roms;
    roms.changed = [news = romsNews_] {
        news->store(true);
    };
    try {
        node_ = std::make_unique<lan::LanNode>(
            lan::LanNode::Setup{.bookFile = places_.bookFile,
                                .lockFile = places_.lockFile,
                                .secrets = places_.secrets,
                                .coverCache = places_.coverCache,
                                .name = name(),
                                .port = places_.port,
                                .remote = remote_,
                                .changed =
                                    [news = news_] {
                                        news->store(true);
                                    },
                                .saves = places_.saves,
                                .profiles = places_.profiles,
                                .play = hooks_.play,
                                .playStatus = hooks_.playStatus,
                                .close = hooks_.close,
                                .invited = hooks_.invited,
                                .portInvited = hooks_.portInvited,
                                .batteryLow = hooks_.batteryLow,
                                .joinAsked = hooks_.joinAsked,
                                .joinAnswered = hooks_.joinAnswered,
                                .launchAsked = hooks_.launchAsked,
                                .launchAnswered = hooks_.launchAnswered,
                                .fileAsked = hooks_.fileAsked,
                                .fileStepped = hooks_.fileStepped,
                                .frameGenModules = hooks_.frameGenModules,
                                .logins = hooks_.logins,
                                .roms = std::move(roms),
                                .heard = hooks_.heard});
    } catch (const std::runtime_error& error) {
        lucent::error("lan", "LAN cannot start: {}", error.what());
        hooks_.say("LAN couldn't start. " + ui::sentence(error.what()), true);
        return;
    }
    door_->open(*node_);
    offerGames();
    node_->shareRoms(roms_);
    // The imports of the node before it are gone.
    romsNews_->store(true);
    look();
}

void LanService::look() {
    looked_ = std::chrono::steady_clock::now();
    standing_.set(node_ == nullptr ? Standing{}
                                   : Standing{.on = true,
                                              .status = node_->status(),
                                              .seen = node_->sightings(),
                                              .paired = node_->paired()});
}

void LanService::stop() {
    stopAskers();
    question_.close();
    closeCard();
    door_->close();
    node_.reset();
    asked_.reset();
    look();
    if (remote_->replace({})) {
        hooks_.remoteChanged();
    }
}

void LanService::share(const std::vector<library::Game>& games, std::string hosting,
                       std::vector<std::string> home) {
    shared_ = games;
    hosting_ = std::move(hosting);
    home_ = std::move(home);
    offerGames();
}

void LanService::offerGames() {
    if (node_ == nullptr) {
        return;
    }
    if (preferences_.values().lanShareGames) {
        node_->share(shared_, hosting_, home_);
        std::vector<library::Game> installable;
        std::ranges::copy_if(shared_, std::back_inserter(installable),
                             [](const library::Game& game) {
                                 // A plugin asks its questions here, where nobody may be.
                                 return !game.installed && Installs::supports(game.source) &&
                                        !game.source.info().plugin;
                             });
        node_->shareInstallable(installable);
    } else {
        node_->share({}, {}, {});
        node_->shareInstallable({});
    }
}

bool LanService::askRoms(std::string hostId, RomsAnswer answer) {
    if (node_ == nullptr || askingRoms_->exchange(true)) {
        return false;
    }
    if (romAsker_.joinable()) {
        romAsker_.join();
    }
    romAsker_ = std::jthread{[node = node_.get(), asking = askingRoms_, hostId = std::move(hostId),
                              answer = std::move(answer)](const std::stop_token& stop) {
        std::string error;
        std::optional<lan::wire::Shelf> shelf = node->romsOf(stop, hostId, error);
        asking->store(false);
        if (!stop.stop_requested()) {
            answer(std::move(shelf), std::move(error));
        }
    }};
    return true;
}

bool LanService::askInstallFiles(std::string hostId, std::string installId, FilesAnswer answer) {
    if (node_ == nullptr || askingInstall_->exchange(true)) {
        return false;
    }
    if (installAsker_.joinable()) {
        installAsker_.join();
    }
    installAsker_ = std::jthread{[node = node_.get(), asking = askingInstall_,
                                  hostId = std::move(hostId), installId = std::move(installId),
                                  answer = std::move(answer)](const std::stop_token& stop) {
        std::string error;
        std::optional<std::vector<lan::wire::RomFile>> files =
            node->installFilesOf(stop, hostId, installId, error);
        asking->store(false);
        if (!stop.stop_requested()) {
            answer(std::move(files), std::move(error));
        }
    }};
    return true;
}

void LanService::shareRoms(lan::RomShelf::Contents contents) {
    roms_ = std::move(contents);
    if (node_ != nullptr) {
        node_->shareRoms(roms_);
    }
}

bool LanService::askToPlay(std::string hostId, lan::wire::PlayChoice choice, std::string profile,
                           std::function<void()> waiting, PlayAnswer answer) {
    if (node_ == nullptr || asking_->exchange(true)) {
        return false;
    }
    if (asker_.joinable()) {
        asker_.join();
    }
    asker_ = std::jthread{[node = node_.get(), asking = asking_, hostId = std::move(hostId),
                           choice = std::move(choice), profile = std::move(profile),
                           waiting = std::move(waiting),
                           answer = std::move(answer)](const std::stop_token& stop) {
        std::string error;
        std::optional<lan::LanNode::PlayOffer> offer =
            node->askToPlay(stop, hostId, choice, profile, waiting, error);
        asking->store(false);
        if (!stop.stop_requested()) {
            answer(std::move(offer), std::move(error));
        }
    }};
    return true;
}

void LanService::playing(std::string id, lan::wire::Seats seats) {
    if (node_ != nullptr) {
        node_->playing(std::move(id), std::move(seats));
    }
}

std::vector<lan::Peer> LanService::announced() const {
    std::vector<lan::Peer> peers;
    const Standing& standing = standing_.get();
    std::ranges::copy_if(standing.paired, std::back_inserter(peers),
                         [&standing](const lan::Peer& peer) {
                             return std::ranges::find(standing.seen, peer.id, &lan::Sighting::id) !=
                                    standing.seen.end();
                         });
    return peers;
}

std::string LanService::peerName(const std::string& peerId) const {
    if (node_ != nullptr) {
        if (const std::optional<lan::Peer> peer = node_->find(peerId)) {
            return peer->name;
        }
    }
    return "that " OPENSU_DISPLAY_NAME;
}

bool LanService::askPeers(std::function<void(const lan::LanNode&, const std::stop_token&)> work) {
    if (node_ == nullptr || askingPeers_->exchange(true)) {
        return false;
    }
    if (peerAsker_.joinable()) {
        peerAsker_.join();
    }
    peerAsker_ = std::jthread{[node = node_.get(), asking = askingPeers_,
                               work = std::move(work)](const std::stop_token& stop) {
        work(*node, stop);
        asking->store(false);
    }};
    return true;
}

bool LanService::askLogin(std::string hostId, lan::wire::LoginStore store, std::stop_token cancel,
                          LoginAnswer answer) {
    return askPeers([hostId = std::move(hostId), store, cancel = std::move(cancel),
                     answer = std::move(answer)](const lan::LanNode& node,
                                                 const std::stop_token& stop) {
        std::stop_source either;
        const auto end = [&either] {
            either.request_stop();
        };
        const std::stop_callback nodeGoes{stop, end};
        const std::stop_callback cancelled{cancel, end};
        std::string error;
        std::optional<std::string> login = node.copyLogin(either.get_token(), hostId, store, error);
        if (either.stop_requested()) {
            if (login) {
                secrets::wipe(*login);
            }
            return;
        }
        answer(std::move(login), std::move(error));
    });
}

bool LanService::askCovers(std::function<void(const lan::LanNode&, const std::stop_token&)> work) {
    if (node_ == nullptr) {
        return false;
    }
    if (coverAsker_.joinable()) {
        coverAsker_.join();
    }
    coverAsker_ =
        std::jthread{[node = node_.get(), work = std::move(work)](const std::stop_token& stop) {
            work(*node, stop);
        }};
    return true;
}

void LanService::pair(const std::string& peerId) {
    if (node_ == nullptr) {
        return;
    }
    std::string refusal;
    if (!node_->pair(peerId, refusal)) {
        hooks_.say("Couldn't pair. " + ui::sentence(refusal), true);
        return;
    }
    sounds_.play(audio::Effect::Open);
    auto card = std::make_unique<ui::ProgressScreen>(
        std::string{cardId},
        [this] {
            const std::optional<lan::GuestPairing::State> state =
                node_ != nullptr ? node_->asking() : std::nullopt;
            if (!state) {
                return ui::ProgressCard{};
            }
            ui::ProgressCard shown{.title = "Pairing with " + state->hostName,
                                   .line = "Asking " + state->hostName + "…",
                                   .fraction = std::nullopt,
                                   .leave = "Cancel"};
            if (state->phase == Phase::Waiting) {
                shown.title = "Code " + state->code;
                shown.line = "Accept on " + state->hostName + " if it shows " + state->code;
            }
            return shown;
        },
        [this] {
            closeCard();
            if (node_ != nullptr) {
                node_->endAsking();
            }
        });
    carded_ = true;
    navigator_.push(std::move(card));
}

void LanService::forget(const std::string& peerId) {
    if (node_ == nullptr) {
        return;
    }
    const std::vector<lan::Peer> peers = node_->paired();
    const auto peer = std::ranges::find(peers, peerId, &lan::Peer::id);
    const std::string shown =
        peer != peers.end() ? peer->name : std::string{"that " OPENSU_DISPLAY_NAME};
    std::string error;
    if (!node_->forget(peerId, error)) {
        hooks_.say("Couldn't remove " + shown + ". " + ui::sentence(error), true);
        return;
    }
    hooks_.say("Removed " + shown, false);
    look();
}

bool LanService::allow(const std::string& peerId, bool copy, std::string& error) {
    if (node_ == nullptr) {
        error = "LAN is off";
        return false;
    }
    const bool kept = node_->allow(peerId, copy, error);
    look();
    return kept;
}

void LanService::service() {
    if (node_ == nullptr) {
        return;
    }
    if (news_->exchange(false)) {
        hooks_.remoteChanged();
        look();
    }
    if (romsNews_->exchange(false)) {
        hooks_.romsChanged();
    }
    serviceQuestion();
    serviceCard();
    if (std::chrono::steady_clock::now() - looked_ >= lookEvery) {
        look();
    }
}

void LanService::serviceQuestion() {
    std::optional<lan::HostPairing::Question> question = node_->question();
    if (question == asked_) {
        return;
    }
    question_.close();
    asked_ = std::move(question);
    if (!asked_) {
        return;
    }
    lucent::info("lan", "{} asks to pair", asked_->guest.name);
    const std::string& guest = asked_->guest.name;
    question_.ask("Pair with " + guest + "?",
                  "Code " + asked_->code + "\n\nAccept only if " + guest +
                      " shows the same code. Paired, each " OPENSU_DISPLAY_NAME
                      " lists the games installed "
                      "on the other.",
                  "Accept", [this](bool accept) {
                      answerQuestion(accept);
                  });
}

void LanService::answerQuestion(bool accept) {
    if (node_ == nullptr || !asked_) {
        return;
    }
    const lan::Peer guest = asked_->guest;
    std::string error;
    if (!node_->answer(guest.id, accept, error)) {
        hooks_.say("Couldn't pair with " + guest.name + ". " + ui::sentence(error), true);
        return;
    }
    hooks_.say((accept ? "Accepted " : "Declined ") + guest.name, false);
    look();
}

void LanService::serviceCard() {
    if (!carded_) {
        return;
    }
    const std::optional<lan::GuestPairing::State> state = node_->asking();
    if (state && (state->phase == Phase::Asking || state->phase == Phase::Waiting)) {
        return;
    }
    closeCard();
    node_->endAsking();
    if (!state) {
        return;
    }
    switch (state->phase) {
    case Phase::Paired:
        hooks_.say("Paired with " + state->hostName, false);
        break;
    case Phase::Declined:
        hooks_.say(state->hostName + " declined to pair", true);
        break;
    case Phase::Failed:
        hooks_.say("Couldn't pair with " + state->hostName + ". " + ui::sentence(state->problem),
                   true);
        break;
    case Phase::Asking:
    case Phase::Waiting:
    case Phase::Cancelled:
        break;
    }
    look();
}

void LanService::closeCard() {
    if (!std::exchange(carded_, false)) {
        return;
    }
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (screen->id() == cardId) {
            sounds_.play(audio::Effect::Close);
            navigator_.closeFrom(*screen);
            return;
        }
    }
}

LanService::Glance LanService::glance() const {
    if (node_ == nullptr) {
        return {};
    }
    const Standing& standing = standing_.get();
    Glance glance{
        .on = true, .seen = standing.seen.size(), .paired = standing.paired.size(), .code = {}};
    if (asked_) {
        glance.code = asked_->code;
    } else if (const std::optional<lan::GuestPairing::State> state = node_->asking()) {
        glance.code = state->code;
    }
    return glance;
}

} // namespace opensu::app
