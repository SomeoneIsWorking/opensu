#include "lan_netplay.hpp"

#include <algorithm>
#include <chrono>
#include <stop_token>
#include <thread>
#include <utility>

#include "gpu2d/ui/screen.hpp"
#include "library/linked_play.hpp"
#include "lucent/log.h"
#include "secrets/crypto.hpp"
#include "ui/message_text.hpp"

namespace opensu::app {
namespace {

constexpr auto pollEvery = std::chrono::seconds{1};
constexpr auto waitAtMost = std::chrono::seconds{125};

} // namespace

LanNetplay::LanNetplay(LanService& lan, gpu2d::ui::Navigator& navigator,
                       audio::SdlSoundPlayer& sounds, NetplayRun& run, Hooks hooks)
    : lan_{lan}, navigator_{navigator}, sounds_{sounds}, run_{run}, hooks_{std::move(hooks)} {
}

bool LanNetplay::refused(lan::LanNode& node, const lan::NetplayAsks::Question& asked,
                         const library::Game& game) {
    const lan::wire::NetplayFacts here = run_.factsOf(game);
    const lan::wire::NetplayFacts& theirs = asked.rom.facts;
    const std::string toAsker = lan::netplayDifference(here, theirs);
    if (toAsker.empty()) {
        return false;
    }
    const std::string said = asked.peer.name + " cannot play " + asked.rom.title + ": " +
                             lan::netplayDifference(theirs, here);
    lucent::info("lan", "{}", said);
    node.netplay().decline(asked.peer.id, toAsker, lan::NetplayAsks::Clock::now());
    hooks_.say(said, true);
    return true;
}

std::vector<ui::GameSettingsView::Partner> LanNetplay::partners() const {
    std::vector<ui::GameSettingsView::Partner> partners;
    const lan::LanNode* node = lan_.node();
    if (node == nullptr) {
        return partners;
    }
    for (const lan::Sighting& seen : node->sightings()) {
        if (const std::optional<lan::Peer> peer = node->find(seen.id)) {
            partners.push_back({peer->id, peer->name});
        }
    }
    return partners;
}

void LanNetplay::play(const library::Game& game, const std::string& peerId) {
    const std::string name = lan_.peerName(peerId);
    const std::filesystem::path own = run_.profileSave(game);
    const bool asking = lan_.askPeers(
        [arrived = arrived_, game = game, peerId = peerId, name = name, own = own,
         facts = run_.factsOf(game)](const lan::LanNode& node, const std::stop_token& stop) {
            std::string refusal;
            std::error_code failed;
            const secrets::crypto::Bytes salt =
                secrets::crypto::randomBytes(secrets::crypto::nonceBytes);
            const lan::wire::NetplayAsk ask{.console = game.sourceId,
                                            .file = game.file.filename().string(),
                                            .title = game.title,
                                            .size = std::filesystem::file_size(game.file, failed),
                                            .sha256 = NetplayRun::sha256Of(game.file),
                                            .salt = salt,
                                            .facts = facts,
                                            .clock = lan::netplayClockNow()};
            std::string ownSave = NetplayRun::contentsOf(own);
            node.netplay().handOver(peerId, ask.sha256, ownSave);
            std::optional<Agreed> agreed;
            if (node.askNetplay(stop, peerId, ask, refusal)) {
                const auto until = std::chrono::steady_clock::now() + waitAtMost;
                refusal = "no answer came";
                while (!stop.stop_requested() && std::chrono::steady_clock::now() < until) {
                    std::this_thread::sleep_for(pollEvery);
                    const std::optional<lan::wire::NetplayVerdict> verdict =
                        node.netplayStatus(stop, peerId, ask.sha256, refusal);
                    if (!verdict) {
                        break;
                    }
                    if (verdict->verdict == "declined") {
                        refusal = verdict->refusal.empty() ? "it was declined" : verdict->refusal;
                        break;
                    }
                    if (verdict->verdict != "allowed") {
                        continue;
                    }
                    std::optional<std::string> hostSave =
                        node.netplaySave(stop, peerId, ask.sha256, refusal);
                    std::optional<std::string> address = node.addressOf(peerId, refusal);
                    std::optional<lan::StreamKeys> keys =
                        node.netplayKeys(peerId, salt, verdict->salt, refusal);
                    if (hostSave && address && keys) {
                        agreed = Agreed{.game = game,
                                        .slot = 1,
                                        .peerName = name,
                                        .askerId = {},
                                        .salt = {},
                                        .peer = *address + ":" + std::to_string(verdict->port),
                                        .keys = std::move(*keys),
                                        .saves = {std::move(*hostSave), std::move(ownSave)},
                                        .clock = {.epochMs = verdict->clockMs,
                                                  .utcOffset = ask.clock.utcOffset}};
                    }
                    break;
                }
            }
            if (stop.stop_requested()) {
                return;
            }
            const std::lock_guard lock{arrived->mutex};
            if (agreed) {
                arrived->agreed.push_back(std::move(*agreed));
            } else {
                arrived->refusals.push_back("No game with " + name + ": " + refusal);
            }
        });
    if (!asking) {
        hooks_.say("Couldn't reach " + name + " just now. Try again in a moment.", true);
        return;
    }
    lucent::info("lan", "asking {} to play {} together", name, game.title);
    hooks_.say("Allow it on " + name, false);
}

void LanNetplay::service() {
    serviceQuestion();
    serviceStart();
    std::vector<Agreed> agreed;
    std::vector<std::string> refusals;
    {
        const std::lock_guard lock{arrived_->mutex};
        agreed.swap(arrived_->agreed);
        refusals.swap(arrived_->refusals);
    }
    for (const std::string& refusal : refusals) {
        lucent::info("lan", "{}", refusal);
        hooks_.say(refusal, true);
    }
    for (Agreed& session : agreed) {
        begin(std::move(session));
    }
}

void LanNetplay::serviceStart() {
    if (!starting_) {
        return;
    }
    const std::optional<std::uint16_t> port = hooks_.sessionPort();
    if (!port) {
        return;
    }
    if (lan::LanNode* node = lan_.node(); node != nullptr) {
        node->netplay().allow(starting_->askerId, *port, starting_->salt, starting_->clockMs,
                              lan::NetplayAsks::Clock::now());
    }
    starting_.reset();
}

void LanNetplay::serviceQuestion() {
    lan::LanNode* node = lan_.node();
    std::optional<lan::NetplayAsks::Question> question =
        node != nullptr ? node->netplay().question(lan::NetplayAsks::Clock::now()) : std::nullopt;
    if (question == asked_) {
        return;
    }
    closeQuestion();
    asked_ = std::move(question);
    if (!asked_ || node == nullptr) {
        return;
    }
    const lan::NetplayAsks::Question& asked = *asked_;
    const library::Game* game = NetplayRun::romOf(hooks_.games(), asked.rom);
    if (game == nullptr) {
        node->netplay().decline(asked.peer.id, "it does not have this ROM",
                                lan::NetplayAsks::Clock::now());
        hooks_.say(asked.peer.name + " asked to play " + asked.rom.title + ", not here", true);
        return;
    }
    if (refused(*node, asked, *game)) {
        return;
    }
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    choices.push_back(gpu2d::ui::Dialog::Choice{.label = "Decline",
                                                .chosen =
                                                    [this] {
                                                        answer(false);
                                                    },
                                                .kind = gpu2d::ui::ButtonKind::Normal,
                                                .exits = true});
    choices.push_back(gpu2d::ui::Dialog::Choice{.label = "Play",
                                                .chosen =
                                                    [this] {
                                                        answer(true);
                                                    },
                                                .kind = gpu2d::ui::ButtonKind::Primary,
                                                .exits = true});
    questionTitle_ = "Play " + asked.rom.title + " with " + asked.peer.name + "?";
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<gpu2d::ui::Dialog>(
        questionTitle_, "Each of you plays as your own profile and keeps your own save.",
        std::move(choices), 0));
}

void LanNetplay::answer(bool allow) {
    lan::LanNode* node = lan_.node();
    if (node == nullptr || !asked_) {
        return;
    }
    const lan::NetplayAsks::Question asked = *asked_;
    const auto now = lan::NetplayAsks::Clock::now();
    questionTitle_.clear();
    if (!allow) {
        node->netplay().decline(asked.peer.id, {}, now);
        return;
    }
    const library::Game* found = NetplayRun::romOf(hooks_.games(), asked.rom);
    if (found == nullptr || !library::linkable(*found)) {
        node->netplay().decline(asked.peer.id, "it cannot link this game", now);
        return;
    }
    const library::Game game = *found;
    const secrets::crypto::Bytes salt = secrets::crypto::randomBytes(secrets::crypto::nonceBytes);
    std::string ownSave = NetplayRun::contentsOf(run_.profileSave(game));
    node->netplay().handOver(asked.peer.id, asked.rom.sha256, ownSave);
    node->netplay().accept(asked.peer.id, now);
    const bool pulling = lan_.askPeers(
        [arrived = arrived_, asked = asked, game = game, salt = salt, ownSave = std::move(ownSave),
         clock = asked.clockAt(now)](const lan::LanNode& node, const std::stop_token& stop) {
            std::string error;
            std::optional<std::string> guestSave =
                node.netplaySave(stop, asked.peer.id, asked.rom.sha256, error);
            std::optional<lan::StreamKeys> keys =
                node.netplayKeys(asked.peer.id, asked.rom.salt, salt, error);
            if (stop.stop_requested()) {
                return;
            }
            const std::lock_guard lock{arrived->mutex};
            if (!guestSave || !keys) {
                node.netplay().decline(asked.peer.id, error, lan::NetplayAsks::Clock::now());
                arrived->refusals.push_back("No game with " + asked.peer.name + ": " + error);
                return;
            }
            arrived->agreed.push_back(Agreed{.game = game,
                                             .slot = 0,
                                             .peerName = asked.peer.name,
                                             .askerId = asked.peer.id,
                                             .salt = salt,
                                             .peer = {},
                                             .keys = std::move(*keys),
                                             .saves = {ownSave, std::move(*guestSave)},
                                             .clock = clock});
        });
    if (!pulling) {
        node->netplay().decline(asked.peer.id, "it could not take your save", now);
        hooks_.say("Couldn't reach " + asked.peer.name + " just now. Try again in a moment.", true);
    }
}

void LanNetplay::closeQuestion() {
    if (questionTitle_.empty()) {
        return;
    }
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (screen->id() == "dialog" && screen->title() == questionTitle_) {
            navigator_.closeFrom(*screen);
            break;
        }
    }
    questionTitle_.clear();
}

void LanNetplay::tellAsker(const std::string& askerId, const std::string& why) {
    lan::LanNode* node = lan_.node();
    if (node != nullptr && !askerId.empty()) {
        node->netplay().decline(askerId, why, lan::NetplayAsks::Clock::now());
    }
}

void LanNetplay::begin(Agreed agreed) {
    const bool host = agreed.slot == 0;
    const std::string why =
        run_.begin({.game = agreed.game,
                    .slot = agreed.slot,
                    .peer = agreed.peer,
                    .port = 0,
                    .sendKey = host ? agreed.keys.host : agreed.keys.guest,
                    .receiveKey = host ? agreed.keys.guest : agreed.keys.host,
                    .saves = {std::move(agreed.saves[0]), std::move(agreed.saves[1])},
                    .clock = agreed.clock,
                    .delay = 0});
    if (!why.empty()) {
        hooks_.say("The game with " + agreed.peerName + " didn't start. " + ui::sentence(why),
                   true);
        tellAsker(agreed.askerId, why);
        return;
    }
    if (host) {
        starting_ = Starting{
            .askerId = agreed.askerId, .salt = agreed.salt, .clockMs = agreed.clock.epochMs};
    }
}

void LanNetplay::ended(const library::Game& /*game*/) {
    if (starting_) {
        tellAsker(starting_->askerId, "its game did not start");
        starting_.reset();
    }
}

} // namespace opensu::app
