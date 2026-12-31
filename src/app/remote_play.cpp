#include "remote_play.hpp"
#include "slow_fill.hpp"
#include "ui/message_text.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "launch/process_tree.hpp"
#include "library/emulator_choice.hpp"
#include "lucent/log.h"
#include "secrets/secret.hpp"
#include "stream/remote_reach.hpp"
#include "stream/udp_socket.hpp"

namespace opensu::app {
namespace {

constexpr std::uint64_t nanosPerMicro = 1000;
/// Pictures a refresh from which every refresh shows one.
constexpr double nearRefresh = 0.9;

using Clock = std::chrono::steady_clock;

/// How long an answer waits for the guest to ask how its ask stands.
constexpr std::chrono::seconds answerKept{30};
/// How often a guest waiting on the game's start hears its step again: a datagram can be lost.
constexpr std::chrono::milliseconds stageEvery{500};
/// How often the guests are told that their idle game is about to be suspended.
constexpr std::chrono::seconds warnEvery{10};
/// How often guests hear the game's panel and shape, which a core may name late.
constexpr std::chrono::seconds factsEvery{1};
/// The longest side of a picture sent at its own size, for the guest to upscale.
constexpr int lowResSide = 640;
/// The guest Play online found, who is paired with nobody, and how long the player's game has to
/// start for it.
constexpr std::string_view onlineId = "online";
constexpr std::string_view onlineName = "Online player";
constexpr std::chrono::minutes onlineStart{2};

void wipe(lan::StreamKeys& keys) {
    secrets::wipeBytes(keys.host.data(), keys.host.size());
    secrets::wipeBytes(keys.guest.data(), keys.guest.size());
}

/// `names` as "A", "A and B", "A, B and C".
std::string listOf(const std::vector<std::string>& names) {
    std::string text;
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (i > 0) {
            text += i + 1 == names.size() ? " and " : ", ";
        }
        text += names[i];
    }
    return text;
}

} // namespace

RemotePlay::RemotePlay(Screen screen, Hooks hooks)
    : screen_{std::move(screen)}, hooks_{std::move(hooks)} {
}

RemotePlay::~RemotePlay() {
    if (guest_) {
        guest_->end(OPENSU_DISPLAY_NAME " closed");
    }
    const std::lock_guard lock{hostMutex_};
    if (hosted_) {
        for (const std::unique_ptr<Guest>& guest : hosted_->guests) {
            if (guest->stream) {
                guest->stream->end(OPENSU_DISPLAY_NAME " closed");
            }
        }
    }
    for (Ask& ask : asks_) {
        wipe(ask.keys);
    }
}

std::uint16_t RemotePlay::openStream(Hosted& hosted, Guest& guest, const lan::StreamKeys& keys) {
    stream::HostInput& player = *guest.input;
    stream::PlayerWatch& watch = guest.watch;
    watch.begin(Clock::now());
    guest.stream = std::make_unique<stream::HostStream>(stream::HostStream::Setup{
        .keys = keys,
        .guest = guest.peer.name,
        .pad =
            [&player, &watch](const stream::wire::PadState& state) {
                if (watch.pad(state, Clock::now())) {
                    player.pad(state);
                }
            },
        .motion =
            [&player](const stream::wire::PadMotion& motion) {
                player.motion(motion);
            },
        .keyboard =
            [&player, &watch](const stream::wire::KeyState& state) {
                if (watch.keys(state, Clock::now())) {
                    player.keys(state);
                }
            },
        .mouse =
            [&player, &watch](const stream::wire::MouseState& state) {
                if (watch.mouse(state, Clock::now())) {
                    player.mouse(state);
                }
            },
        .mapping =
            [&player](const stream::wire::PadMapping& mapping) {
                player.mapping(mapping);
            },
        .encoders = stream::hostableHere(),
        .way = guest.online ? stream::LinkWay::Internet : stream::LinkWay::Lan,
        .port = guest.online ? guest.online->port : std::uint16_t{0},
        .guestAt = guest.online ? std::optional{guest.online->peer} : std::nullopt});
    hosted.audience.add(*guest.stream);
    return guest.stream->port();
}

std::uint16_t RemotePlay::admit(Hosted& hosted, const Seat& seat, const lan::StreamKeys& keys,
                                std::unique_ptr<OnlineWay> online) {
    auto guest = std::make_unique<Guest>();
    guest->online = std::move(online);
    static_cast<Seat&>(*guest) = seat;
    std::shared_ptr<gamepad::VirtualPad> pad = seat.own ? hooks_.lendPad() : hooks_.seatPad();
    const bool lent = pad != nullptr;
    if (seat.motion && !seat.own && screen_.guestPads == stream::GuestPads::Made) {
        if (pad) {
            // A game in Isolated Steam's sandbox reads only the kept pads.
            lucent::warn("remote",
                         "{}'s pad has motion sensors, but its seat is a kept pad, "
                         "which carries none",
                         seat.peer.name);
        } else if (hooks_.motionPad) {
            pad = hooks_.motionPad(hosted.gameId);
        }
        if (!pad) {
            lucent::warn("remote", "{} plays an Xbox pad here: its motion is dropped",
                         seat.peer.name);
        }
    }
    guest->input = std::make_unique<stream::HostInput>(
        seat.withKeys ? std::optional{screen_.display} : std::nullopt, pad, lent,
        screen_.guestPads);
    const std::uint16_t port = openStream(hosted, *guest, keys);
    lucent::info("remote", "{} is guest {} of {}, its pad {}, its stream on UDP port {}",
                 seat.peer.name, hosted.guests.size() + 1,
                 hosted.title.empty() ? hosted.gameId : hosted.title, guest->input->padNode(),
                 port);
    hosted.guests.push_back(std::move(guest));
    return port;
}

std::uint16_t RemotePlay::takeOver(Hosted& hosted, Guest& guest, const lan::Peer& peer,
                                   const lan::StreamKeys& keys) {
    if (guest.stream) {
        hosted.audience.remove(*guest.stream);
        guest.stream->end("Continued on " + peer.name);
        guest.stream.reset();
    }
    guest.input->rest();
    const std::string from = guest.peer.name;
    guest.peer = peer;
    const std::uint16_t port = openStream(hosted, guest, keys);
    lucent::info("remote", "{} continues {} from {} on its pad {}, its stream on UDP port {}",
                 peer.name, hosted.title, from, guest.input->padNode(), port);
    const std::lock_guard lock{*answerMutex_};
    news_->emplace_back(peer.name + " continues " + hosted.title, false);
    return port;
}

std::optional<lan::PlayOutcome> RemotePlay::continueSeat(const lan::Peer& peer,
                                                         const std::string& gameId,
                                                         const std::string& profile,
                                                         const lan::StreamKeys& keys) {
    if (hosted_ ? hosted_->gameId != gameId : !busy_ || runningId_ != gameId) {
        return std::nullopt;
    }
    const auto continued = [](std::uint16_t port, bool joined) {
        return lan::PlayOutcome{
            .port = port, .waiting = false, .joined = joined, .continued = true, .refusal = {}};
    };
    if (hosted_) {
        Hosted& hosted = *hosted_;
        const auto seat = std::ranges::find_if(hosted.guests, [&profile](const auto& guest) {
            return guest->linked && guest->profile == profile;
        });
        if (seat != hosted.guests.end()) {
            const bool started = hosted.forGuest && seat == hosted.guests.begin();
            return continued(takeOver(hosted, **seat, peer, keys), !started);
        }
        if (hosted.forGuest || hosted.guests.size() >= maxGuests) {
            return std::nullopt;
        }
    }
    if (!hosted_) {
        hostOwnGame(gameId, runningTitle_);
    }
    const bool same = profile == hosted_->profile;
    // A paired device continues it as the profile playing it.
    const std::uint16_t port = admit(*hosted_,
                                     Seat{.peer = peer,
                                          .profile = hosted_->profile,
                                          .linked = same,
                                          .withKeys = true,
                                          .own = true},
                                     keys);
    return continued(port, true);
}

bool RemotePlay::seated(const Hosted& hosted, const std::string& profile) const {
    return (!hosted.forGuest && runningProfile_ == profile) ||
           std::ranges::any_of(hosted.guests, [&profile](const std::unique_ptr<Guest>& guest) {
               return guest->linked && guest->profile == profile;
           });
}

void RemotePlay::openPicture(Hosted& hosted) {
    hosted.video = std::make_unique<stream::HostVideo>(hosted.audience, *screen_.stage);
    hosted.window = std::make_unique<stream::GameWindow>(screen_.display);
}

std::string RemotePlay::bringBack(const lan::Peer& peer, const lan::wire::PlayChoice& choice,
                                  const std::string& profile) {
    const auto found = std::ranges::find(suspended_, choice.game, &Hosted::gameId);
    if (found == suspended_.end()) {
        return {};
    }
    Hosted& waiting = **found;
    if (hosted_) {
        return "it is streaming " + hosted_->title + " now";
    }
    if (busy_) {
        return runningTitle_.empty() ? "a game is already running there"
                                     : "it is playing " + runningTitle_ + " now";
    }
    if (choice.join) {
        return waiting.title + " is suspended there";
    }
    // Its one player comes back, from this device or another with the profile.
    if (waiting.forGuest &&
        std::ranges::none_of(waiting.guests, [&](const std::unique_ptr<Guest>& guest) {
            return guest->peer.id == peer.id || (guest->linked && guest->profile == profile);
        })) {
        return waiting.title + " is suspended there for " + waiting.guests.front()->peer.name;
    }
    if (std::string why = hosting(); !why.empty()) {
        return why;
    }
    openPicture(waiting);
    if (!waiting.audio) {
        waiting.audio = std::make_unique<stream::HostAudio>(waiting.audience, std::string{});
    }
    hosted_ = std::move(*found);
    suspended_.erase(found);
    return {};
}

void RemotePlay::hostOwnGame(const std::string& gameId, const std::string& title) {
    auto hosted = std::make_unique<Hosted>();
    hosted->gameId = gameId;
    hosted->title = title;
    hosted->profile = runningProfile_;
    hosted->launched = true;
    openPicture(*hosted);
    hosted->audio = std::make_unique<stream::HostAudio>(hosted->audience, std::string{});
    lucent::info("remote", "streaming {} as it plays here", hosted->title);
    hosted_ = std::move(hosted);
}

lan::PlayOutcome RemotePlay::waitFor(const lan::Peer& peer, const std::string& gameId,
                                     const std::string& profile, bool linked,
                                     const lan::wire::PlayChoice& choice,
                                     const lan::StreamKeys& keys) {
    const bool takeOver = choice.takeOver;
    const auto found = std::ranges::find(asks_, peer.id, [](const Ask& ask) {
        return ask.peer.id;
    });
    if (found != asks_.end()) {
        wipe(found->keys);
        asks_.erase(found);
    }
    const auto sent = std::ranges::find_if(sent_, [&](const Sent& invited) {
        return invited.peerId == peer.id && invited.gameId == gameId;
    });
    const bool invited = sent != sent_.end();
    if (invited) {
        sent_.erase(sent);
    }
    asks_.push_back(Ask{.peer = peer,
                        .gameId = gameId,
                        .profile = profile,
                        .linked = linked,
                        .keys = keys,
                        .at = Clock::now(),
                        .verdict = invited ? Ask::Verdict::Allowed : Ask::Verdict::Waiting,
                        .why = {},
                        .askedOn = {},
                        .askedHere = false,
                        .takeOver = takeOver,
                        .motion = choice.motion});
    lucent::info("remote", "{} {} the game here", peer.name,
                 invited    ? "takes its invitation to"
                 : takeOver ? "asks to continue"
                            : "asks to join");
    return lan::PlayOutcome{
        .port = std::nullopt, .waiting = true, .joined = true, .continued = false, .refusal = {}};
}

std::vector<std::string> RemotePlay::seats(const std::string& gameId) const {
    const std::lock_guard lock{hostMutex_};
    const auto open = published_.find(gameId);
    return open == published_.end() ? std::vector<std::string>{} : open->second.profiles;
}

std::string RemotePlay::hosting() const {
    if (std::string missing = stream::hostingMissing(); !missing.empty()) {
        return missing;
    }
    if (screen_.stage == nullptr) {
        return "it does not run inside Gamescope, whose screen it would stream";
    }
    return {};
}

lan::PlayOutcome RemotePlay::offer(const lan::Peer& peer, const lan::wire::PlayChoice& choice,
                                   const std::string& profile, bool linked,
                                   const lan::StreamKeys& keys) {
    const std::string& gameId = choice.game;
    const std::lock_guard lock{hostMutex_};
    const auto refuse = [](std::string why) {
        return lan::PlayOutcome{.port = std::nullopt,
                                .waiting = false,
                                .joined = false,
                                .continued = false,
                                .refusal = std::move(why)};
    };
    try {
        if (std::string why = bringBack(peer, choice, profile); !why.empty()) {
            return refuse(std::move(why));
        }
        if (!choice.join) {
            if (std::optional<lan::PlayOutcome> seat = continueSeat(peer, gameId, profile, keys)) {
                return *seat;
            }
        }
    } catch (const std::runtime_error& failure) {
        lucent::warn("remote", "{} cannot continue here: {}", peer.name, failure.what());
        return refuse(failure.what());
    }
    if (hosted_) {
        Hosted& hosted = *hosted_;
        if (hosted.gameId != gameId) {
            return refuse("it is streaming " + hosted.title + " now");
        }
        const auto held = std::ranges::find_if(hosted.guests, [&peer](const auto& guest) {
            return guest->peer.id == peer.id && !guest->stream && !guest->kicked;
        });
        if (held != hosted.guests.end()) {
            try {
                return lan::PlayOutcome{.port = takeOver(hosted, **held, peer, keys),
                                        .waiting = false,
                                        .joined = true,
                                        .continued = false,
                                        .refusal = {}};
            } catch (const std::runtime_error& failure) {
                lucent::warn("remote", "{} cannot take its seat back: {}", peer.name,
                             failure.what());
                return refuse(failure.what());
            }
        }
        if (std::ranges::any_of(hosted.guests, [&peer](const std::unique_ptr<Guest>& guest) {
                return guest->peer.id == peer.id && guest->stream;
            })) {
            return refuse("this " OPENSU_DISPLAY_NAME " plays it there already");
        }
        if (hosted.guests.size() >= maxGuests &&
            std::ranges::none_of(hosted.guests, [&peer](const std::unique_ptr<Guest>& guest) {
                return guest->peer.id == peer.id;
            })) {
            return refuse(hosted.title + " has four guests there");
        }
        return waitFor(peer, gameId, profile, linked, choice, keys);
    }
    if (std::string why = hosting(); !why.empty()) {
        return refuse(std::move(why));
    }
    if (busy_) {
        if (runningId_.empty() || runningId_ != gameId) {
            return refuse(runningTitle_.empty() ? "a game is already running there"
                                                : "it is playing " + runningTitle_ + " now");
        }
        return waitFor(peer, gameId, profile, linked, choice, keys);
    }
    try {
        auto hosted = std::make_unique<Hosted>();
        hosted->gameId = gameId;
        hosted->option = choice.option;
        hosted->profile = profile;
        hosted->forGuest = true;
        hosted->leadScreen =
            stream::PictureSize{.width = choice.screenWidth, .height = choice.screenHeight};
        const std::uint16_t port = admit(*hosted,
                                         Seat{.peer = peer,
                                              .profile = profile,
                                              .linked = linked,
                                              .withKeys = true,
                                              .own = false,
                                              .motion = choice.motion},
                                         keys);
        openPicture(*hosted);
        hosted->audio = std::make_unique<stream::HostAudio>(
            hosted->audience, "opensu.remote." + std::to_string(port));
        hosted_ = std::move(hosted);
        return lan::PlayOutcome{
            .port = port, .waiting = false, .joined = false, .continued = false, .refusal = {}};
    } catch (const std::runtime_error& failure) {
        lucent::warn("remote", "cannot stream to {}: {}", peer.name, failure.what());
        return refuse(failure.what());
    }
}

std::optional<settings::ScreenSize> RemotePlay::playerScreen() const {
    const std::lock_guard lock{hostMutex_};
    if (!hosted_) {
        return std::nullopt;
    }
    return playerScreenOf(*hosted_);
}

RemotePlay::GuestList::const_iterator RemotePlay::playerSeat(const Hosted& hosted) {
    const auto lead = std::ranges::find_if(hosted.guests, [](const std::unique_ptr<Guest>& guest) {
        return guest->own && !guest->kicked;
    });
    if (lead != hosted.guests.end() || !hosted.forGuest || hosted.guests.empty() ||
        hosted.guests.front()->kicked) {
        return lead;
    }
    return hosted.guests.begin();
}

std::optional<settings::ScreenSize> RemotePlay::playerScreenOf(const Hosted& hosted) {
    const auto seat = playerSeat(hosted);
    if (seat == hosted.guests.end()) {
        return std::nullopt;
    }
    const Guest* seated = seat->get();
    stream::PictureSize screen = seated->stream ? seated->stream->shownIn() : stream::PictureSize{};
    if (screen.width <= 0 || screen.height <= 0) {
        screen = hosted.leadScreen;
    }
    if (screen.width <= 0 || screen.height <= 0) {
        return std::nullopt;
    }
    return settings::ScreenSize{.width = screen.width, .height = screen.height};
}

std::optional<lan::wire::PlayVerdict> RemotePlay::playStatus(const lan::Peer& peer,
                                                             const std::string& gameId) {
    const std::lock_guard lock{hostMutex_};
    lapseAsks();
    const auto found = std::ranges::find_if(asks_, [&](const Ask& ask) {
        return ask.peer.id == peer.id && ask.gameId == gameId;
    });
    if (found == asks_.end()) {
        return std::nullopt;
    }
    lan::wire::PlayVerdict verdict{.verdict = "waiting", .port = 0, .why = {}};
    if (found->verdict == Ask::Verdict::Waiting) {
        return verdict;
    }
    Ask ask = std::move(*found);
    asks_.erase(found);
    verdict.verdict = "declined";
    if (ask.verdict == Ask::Verdict::Allowed) {
        try {
            if (!hosted_) {
                hostOwnGame(ask.gameId, runningTitle_);
            }
            const auto held = std::ranges::find_if(hosted_->guests, [&ask](const auto& guest) {
                return guest->peer.id == ask.peer.id && !guest->stream;
            });
            if (hosted_->gameId != ask.gameId) {
                verdict.why = "it is streaming " + hosted_->title + " now";
            } else if (ask.takeOver) {
                verdict.port = takeAskedSeat(ask);
                verdict.verdict = "accepted";
            } else if (held != hosted_->guests.end()) {
                verdict.port = takeOver(*hosted_, **held, ask.peer, ask.keys);
                verdict.verdict = "accepted";
            } else if (hosted_->guests.size() >= maxGuests) {
                verdict.why = hosted_->title + " has four guests there";
            } else {
                verdict.port = admit(*hosted_,
                                     Seat{.peer = ask.peer,
                                          .profile = ask.profile,
                                          // The seat it has already is the one to continue.
                                          .linked = ask.linked && !seated(*hosted_, ask.profile),
                                          .withKeys = false,
                                          .own = false,
                                          .motion = ask.motion},
                                     ask.keys);
                verdict.verdict = "accepted";
            }
        } catch (const std::runtime_error& failure) {
            lucent::warn("remote", "cannot let {} join: {}", peer.name, failure.what());
            verdict.why = failure.what();
            if (hosted_ && hosted_->guests.empty()) {
                hosted_.reset();
            }
        }
    }
    wipe(ask.keys);
    lucent::info("remote", "told {} its ask is {}{}{}", peer.name, verdict.verdict,
                 verdict.why.empty() ? "" : ": ", verdict.why);
    return verdict;
}

void RemotePlay::lapseAsks() {
    const Clock::time_point now = Clock::now();
    for (Ask& ask : asks_) {
        if (ask.verdict == Ask::Verdict::Waiting && now - ask.at > askPatience) {
            ask.verdict = Ask::Verdict::Declined;
            ask.why = "its player did not answer";
            ask.at = now;
        }
    }
    std::erase_if(sent_, [this, now](const Sent& invited) {
        return now - invited.at > askPatience || invited.gameId != runningId_;
    });
    std::erase_if(received_, [now](const Invited& invited) {
        return now - invited.at > askPatience;
    });
    std::erase_if(asks_, [now](Ask& ask) {
        const bool gone = ask.verdict != Ask::Verdict::Waiting && now - ask.at > answerKept;
        if (gone) {
            wipe(ask.keys);
        }
        return gone;
    });
}

std::optional<RemotePlay::JoinQuestion> RemotePlay::joinQuestion() const {
    const std::lock_guard lock{hostMutex_};
    for (const Ask& ask : asks_) {
        if (ask.verdict == Ask::Verdict::Waiting && ask.askedOn.empty()) {
            return JoinQuestion{.peer = ask.peer,
                                .title = hosted_ ? hosted_->title : runningTitle_,
                                .takeOver = ask.takeOver};
        }
    }
    return std::nullopt;
}

std::optional<std::string> RemotePlay::answeredThere(const lan::Peer& peer,
                                                     const lan::wire::JoinAnswer& answer) {
    const std::lock_guard lock{hostMutex_};
    const auto found = std::ranges::find_if(asks_, [&](const Ask& ask) {
        return ask.peer.id == answer.asker && ask.askedOn == peer.id &&
               ask.verdict == Ask::Verdict::Waiting;
    });
    if (found == asks_.end()) {
        return "no ask passed to it waits";
    }
    found->verdict = answer.allow ? Ask::Verdict::Allowed : Ask::Verdict::Declined;
    found->at = Clock::now();
    lucent::info("remote", "the player on {} {} {} to join", peer.name,
                 answer.allow ? "allows" : "declines", found->peer.name);
    return std::nullopt;
}

const RemotePlay::Guest* RemotePlay::playerThere(const Hosted& hosted) const {
    for (const std::unique_ptr<Guest>& guest : hosted.guests) {
        if (guest->stream && !guest->kicked &&
            (guest->own || (hosted.forGuest && guest->profile == hosted.profile))) {
            return guest.get();
        }
    }
    return nullptr;
}

void RemotePlay::passAsks(const Hosted& hosted) {
    std::vector<std::string> unpassed;
    {
        const std::lock_guard lock{*answerMutex_};
        unpassed.swap(*unpassed_);
    }
    const Guest* there = playerThere(hosted);
    for (Ask& ask : asks_) {
        if (ask.verdict != Ask::Verdict::Waiting) {
            continue;
        }
        if (std::ranges::find(unpassed, ask.peer.id) != unpassed.end()) {
            ask.askedHere = true;
        }
        if (!ask.askedOn.empty() &&
            (ask.askedHere || there == nullptr || there->peer.id != ask.askedOn)) {
            ask.askedOn.clear();
        }
        if (!ask.askedOn.empty() || ask.askedHere || there == nullptr) {
            continue;
        }
        const bool passed = hooks_.passAsk(
            there->peer.id,
            lan::wire::JoinAsk{.asker = ask.peer.id,
                               .name = ask.peer.name,
                               .title = hosted.title,
                               .takeOver = ask.takeOver},
            [mutex = answerMutex_, unpassed = unpassed_,
             asker = ask.peer.id](const std::string& why) {
                lucent::warn("remote", "an ask to join could not be passed on: {}", why);
                const std::lock_guard lock{*mutex};
                unpassed->push_back(asker);
            });
        if (!passed) {
            ask.askedHere = true;
            continue;
        }
        ask.askedOn = there->peer.id;
        lucent::info("remote", "passed {}'s ask to join to {}, where its player plays",
                     ask.peer.name, there->peer.name);
    }
}

void RemotePlay::answerJoin(const std::string& peerId, bool allow) {
    const std::lock_guard lock{hostMutex_};
    const auto found = std::ranges::find_if(asks_, [&peerId](const Ask& ask) {
        return ask.peer.id == peerId && ask.verdict == Ask::Verdict::Waiting;
    });
    if (found == asks_.end()) {
        return;
    }
    found->verdict = allow ? Ask::Verdict::Allowed : Ask::Verdict::Declined;
    found->at = Clock::now();
    lucent::info("remote", "the player {} {} to {}", allow ? "allows" : "declines",
                 found->peer.name, found->takeOver ? "continue" : "join");
    hooks_.say(allow ? found->peer.name + (found->takeOver ? " continues" : " joins")
                     : "Declined " + found->peer.name,
               false);
}

bool RemotePlay::takesGuests() const {
    const std::lock_guard lock{hostMutex_};
    return screen_.stage != nullptr && !runningId_.empty() &&
           (!hosted_ || hosted_->guests.size() < maxGuests);
}

std::vector<lan::Peer> RemotePlay::guests() const {
    const std::lock_guard lock{hostMutex_};
    std::vector<lan::Peer> peers;
    if (hosted_) {
        std::ranges::transform(hosted_->guests, std::back_inserter(peers),
                               [](const std::unique_ptr<Guest>& guest) {
                                   return guest->peer;
                               });
    }
    return peers;
}

std::optional<std::chrono::steady_clock::time_point> RemotePlay::guestsPlayed() const {
    const std::lock_guard lock{hostMutex_};
    return hosted_ ? lastPlayed(*hosted_) : std::nullopt;
}

std::optional<Clock::time_point> RemotePlay::lastPlayed(const Hosted& hosted) {
    std::optional<Clock::time_point> played;
    for (const std::unique_ptr<Guest>& guest : hosted.guests) {
        if (guest->stream) {
            played = std::max(played, std::optional{guest->watch.lastPlayed()});
        }
    }
    return played;
}

std::vector<lan::Peer> RemotePlay::notGuests(std::vector<lan::Peer> peers) const {
    const std::vector<lan::Peer> playing = guests();
    std::erase_if(peers, [&playing](const lan::Peer& peer) {
        return std::ranges::find(playing, peer.id, &lan::Peer::id) != playing.end();
    });
    return peers;
}

bool RemotePlay::closesWithGuest() const {
    const std::lock_guard lock{hostMutex_};
    return hosted_ && hosted_->forGuest && hosted_->guests.size() == 1;
}

void RemotePlay::invite(const lan::Peer& peer) {
    const lan::wire::Invitation game = [&] {
        const std::lock_guard lock{hostMutex_};
        std::erase_if(sent_, [&peer](const Sent& invited) {
            return invited.peerId == peer.id;
        });
        sent_.push_back(Sent{.peerId = peer.id, .gameId = runningId_, .at = Clock::now()});
        return lan::wire::Invitation{runningId_, runningTitle_};
    }();
    const bool told = hooks_.invite(
        peer.id, game,
        [mutex = answerMutex_, news = news_, name = peer.name](const std::string& why) {
            const std::lock_guard lock{*mutex};
            news->emplace_back(name + " cannot join: " + why, true);
        });
    if (!told) {
        hooks_.say("Cannot invite " + peer.name + " now: LAN is off or busy", true);
        return;
    }
    lucent::info("remote", "invited {} to {}", peer.name, game.title);
    hooks_.say("Invited " + peer.name + " to " + game.title, false);
}

void RemotePlay::kick(const std::string& peerId) {
    const std::lock_guard lock{hostMutex_};
    if (!hosted_) {
        return;
    }
    const auto found = std::ranges::find_if(hosted_->guests, [&peerId](const auto& guest) {
        return guest->peer.id == peerId;
    });
    if (found == hosted_->guests.end()) {
        return;
    }
    (*found)->kicked = true;
    if ((*found)->stream) {
        (*found)->stream->end(hooks_.name() + " removed you");
    }
    lucent::info("remote", "the player removed {}", (*found)->peer.name);
    hooks_.say("Removed " + (*found)->peer.name, false);
}

std::optional<lan::Peer> RemotePlay::seatThere() const {
    const std::lock_guard lock{hostMutex_};
    if (!hosted_) {
        return std::nullopt;
    }
    const auto seat = playerSeat(*hosted_);
    return seat == hosted_->guests.end() ? std::nullopt : std::optional{(*seat)->peer};
}

std::string RemotePlay::playedFrom() const {
    const std::lock_guard lock{hostMutex_};
    const Guest* there = hosted_ && hosted_->forGuest ? playerThere(*hosted_) : nullptr;
    return there != nullptr && there->stream->joined() ? there->peer.id : std::string{};
}

void RemotePlay::continueHere() {
    const std::lock_guard lock{hostMutex_};
    if (!hosted_) {
        return;
    }
    Hosted& hosted = *hosted_;
    const auto seat = playerSeat(hosted);
    if (seat == hosted.guests.end()) {
        return;
    }
    Guest& guest = **seat;
    const std::string name = guest.peer.name;
    if (guest.stream) {
        hosted.audience.remove(*guest.stream);
        guest.stream->end("Continued on " + hooks_.name());
        guest.stream.reset();
    }
    if (!guest.own) {
        // The seat's pad keeps its port in the game; the first pad here plays it from now on.
        const bool taken = hooks_.takeSeat(guest.input->seat());
        lucent::info("remote", "the player here continues {} from {} on its pad {}{}", hosted.title,
                     name, guest.input->padNode(), taken ? "" : ": no pad here plays it yet");
        hosted.forGuest = false;
        // The session's sink goes, and the game's sound with it to this computer's output.
        hosted.audio.reset();
        if (hosted.guests.size() > 1) {
            try {
                hosted.audio = std::make_unique<stream::HostAudio>(hosted.audience, std::string{});
            } catch (const std::runtime_error& failure) {
                lucent::warn("remote", "the other guests hear nothing: {}", failure.what());
            }
        }
    } else {
        lucent::info("remote", "the player here takes its seat in {} back from {}", hosted.title,
                     name);
    }
    hooks_.say("You're playing " + hosted.title + " here now, and the stream to " + name +
                   " has stopped.",
               false);
    static_cast<void>(free(hosted, seat));
    hosted.leftEmpty = {};
}

std::uint16_t RemotePlay::takeAskedSeat(const Ask& ask) {
    Hosted& hosted = *hosted_;
    const auto seat = playerSeat(hosted);
    if (seat != hosted.guests.end()) {
        Guest& guest = **seat;
        guest.linked = false;
        return takeOver(hosted, guest, ask.peer, ask.keys);
    }
    if (hosted.forGuest) {
        throw std::runtime_error{"no one plays " + hosted.title + " there to take over from"};
    }
    // The player here plays it: its seat is lent, as to a device that controls games here.
    return admit(hosted,
                 Seat{.peer = ask.peer,
                      .profile = runningProfile_,
                      .linked = false,
                      .withKeys = true,
                      .own = true},
                 ask.keys);
}

std::optional<std::string> RemotePlay::invited(const lan::Peer& peer,
                                               const lan::wire::Invitation& game) {
    if (occupied_) {
        return "it is in a game";
    }
    const std::lock_guard lock{hostMutex_};
    std::erase_if(received_, [&peer](const Invited& invited) {
        return invited.peer.id == peer.id;
    });
    received_.push_back(
        Invited{.peer = peer, .gameId = game.game, .title = game.title, .at = Clock::now()});
    lucent::info("remote", "{} invites this " OPENSU_DISPLAY_NAME " to {}", peer.name, game.title);
    return std::nullopt;
}

std::optional<RemotePlay::Invited> RemotePlay::invitation() const {
    const std::lock_guard lock{hostMutex_};
    return received_.empty() ? std::nullopt : std::optional{received_.front()};
}

void RemotePlay::answerInvitation(const std::string& hostId, bool join) {
    std::optional<Invited> taken;
    {
        const std::lock_guard lock{hostMutex_};
        const auto found = std::ranges::find_if(received_, [&hostId](const Invited& invited) {
            return invited.peer.id == hostId;
        });
        if (found == received_.end()) {
            return;
        }
        taken = std::move(*found);
        received_.erase(found);
    }
    if (join && !hooks_.join(taken->peer.id, taken->gameId)) {
        hooks_.say(taken->title + " is not in this Library yet", true);
    }
}

void RemotePlay::start(const library::Game& game, stream::wire::PadMapping mapping,
                       stream::PictureMemory pictures, stream::PictureSize shownIn,
                       RemoteSeat seat) {
    if (playing()) {
        hooks_.say("Remote play is already on.", false);
        return;
    }
    game_ = game;
    mapping_ = std::move(mapping);
    pictures_ = pictures;
    takingOver_ = seat == RemoteSeat::TakeOver;
    online_.reset();
    waiting_->store(false);
    saidWaiting_ = false;
    asking_ = hooks_.ask(
        game.hostId,
        lan::wire::PlayChoice{.game = game.sourceId,
                              .option = game.remote.option,
                              .screenWidth = shownIn.width,
                              .screenHeight = shownIn.height,
                              .join = seat == RemoteSeat::Beside,
                              .takeOver = takingOver_,
                              .motion = hooks_.padMoves && hooks_.padMoves()},
        [waiting = waiting_] {
            waiting->store(true);
        },
        [mutex = answerMutex_, answer = answer_](std::optional<lan::LanNode::PlayOffer> offer,
                                                 std::string error) {
            const std::lock_guard lock{*mutex};
            *answer = Answer{std::move(offer), std::move(error)};
        });
    if (!asking_) {
        hooks_.say("Cannot ask " + game.hostName + " now: LAN is off or busy", true);
        return;
    }
    lucent::info("remote", "asking {} to stream {}", game.hostName, game.title);
}

void RemotePlay::hostOnline(const std::string& gameId, const std::string& title, OnlineWay way) {
    const std::lock_guard lock{hostMutex_};
    if (hosted_) {
        throw std::runtime_error{"it is streaming " + hosted_->title + " now"};
    }
    if (std::string why = hosting(); !why.empty()) {
        throw std::runtime_error{why};
    }
    hostOwnGame(gameId, title);
    hosted_->launched = false;
    hosted_->starts = true;
    hosted_->startsBy = Clock::now() + onlineStart;
    try {
        const lan::StreamKeys keys = way.keys;
        admit(*hosted_,
              Seat{.peer = {.id = std::string{onlineId}, .name = std::string{onlineName}},
                   .profile = {},
                   .linked = false,
                   .withKeys = false,
                   .own = false},
              keys, std::make_unique<OnlineWay>(std::move(way)));
    } catch (const std::runtime_error&) {
        hosted_.reset();
        throw;
    }
}

void RemotePlay::startOnline(const library::Game& game, stream::wire::PadMapping mapping,
                             stream::PictureMemory pictures, OnlineWay way) {
    if (playing()) {
        hooks_.say("Remote play is already on.", false);
        return;
    }
    game_ = game;
    mapping_ = std::move(mapping);
    pictures_ = pictures;
    takingOver_ = false;
    waiting_->store(false);
    saidWaiting_ = false;
    online_ = std::make_unique<OnlineWay>(std::move(way));
    asking_ = true;
    // The host agreed already: the session starts as after a host's answer.
    const std::lock_guard lock{*answerMutex_};
    *answer_ =
        Answer{lan::LanNode::PlayOffer{.stream = {.address = stream::dotted(online_->peer.ip),
                                                  .port = online_->peer.port},
                                       .keys = online_->keys,
                                       .joined = true,
                                       .continued = false},
               {}};
}

void RemotePlay::playWith(stream::wire::PadMapping mapping) {
    mapping_ = std::move(mapping);
    if (guest_) {
        guest_->mapping(mapping_);
    }
}

std::string RemotePlay::stage() const {
    if (cancelled_) {
        return {};
    }
    if (waiting()) {
        return "Waiting for " + game_.hostName + " to let you in";
    }
    if (asking_) {
        return "Asking " + game_.hostName + " to start the game";
    }
    if (guest_ && !pictured_) {
        const std::string step = guest_->stage();
        return step.empty() ? "Waiting for " + game_.hostName + "'s picture" : step;
    }
    return {};
}

void RemotePlay::cancel() {
    if (asking_) {
        cancelled_ = true;
    } else {
        end();
    }
}

void RemotePlay::end() {
    if (guest_) {
        guest_->end(joined_ ? "the player left" : "the player ended remote play");
        drop();
        hooks_.say((joined_ ? "Left " : "Remote play of ") + game_.title +
                       (joined_ ? " on " + game_.hostName : " ended"),
                   false);
    }
}

void RemotePlay::hostStage(std::string text) {
    const std::lock_guard lock{hostMutex_};
    if (hosted_) {
        hosted_->stage = std::move(text);
        hosted_->stageSent = {};
    }
}

void RemotePlay::service(bool busy, const library::Game* running, const std::string& profile,
                         bool shown, std::span<const Suspended> suspended) {
    busy_ = busy;
    shown_ = shown;
    occupied_ = busy || playing();
    {
        const std::lock_guard lock{*answerMutex_};
        for (const auto& [text, error] : *news_) {
            hooks_.say(text, error);
        }
        news_->clear();
    }
    serviceHost(running, profile, suspended);
    serviceGuest();
}

RemotePlay::GuestList::iterator RemotePlay::free(Hosted& hosted, GuestList::const_iterator at) {
    const bool own = (*at)->own;
    if ((*at)->stream) {
        hosted.audience.remove(*(*at)->stream);
    }
    GuestList::iterator next = hosted.guests.erase(at);
    if (own) {
        hooks_.returnPad();
    }
    return next;
}

void RemotePlay::hold(Hosted& hosted, Guest& guest) {
    hosted.audience.remove(*guest.stream);
    guest.stream.reset();
    guest.input->rest();
    guest.heldSince = Clock::now();
    guest.left = false;
    lucent::info("remote", "{}'s seat in {} is held", guest.peer.name, hosted.title);
}

void RemotePlay::followPlayers() {
    Hosted& hosted = *hosted_;
    if (!hosted.launched) {
        return;
    }
    const auto playing = static_cast<std::size_t>(
        std::ranges::count_if(hosted.guests, [](const std::unique_ptr<Guest>& guest) {
            return guest->stream != nullptr;
        }));
    if (playing > 0) {
        hosted.cannotWait = false;
        if (hooks_.suspended(hosted.gameId)) {
            hosted.leftEmpty = {};
            hooks_.goOn(hosted.gameId);
            return;
        }
        if (!suspendIdle(hosted)) {
            return;
        }
    }
    if (hosted.cannotWait || !hosted.leftEmpty.waits(hosted.forGuest, hosted.guests.size())) {
        return;
    }
    if (!hooks_.suspended(hosted.gameId) && !hooks_.suspend(hosted.gameId)) {
        lucent::info("remote", "{} cannot be suspended", hosted.title);
        hosted.cannotWait = true;
        return;
    }
    lucent::info("remote", "{} waits suspended for a player", hosted.title);
    hooks_.say(hosted.title + " is suspended and can be resumed", false);
    if (!hosted.forGuest) {
        while (!hosted.guests.empty()) {
            static_cast<void>(free(hosted, hosted.guests.begin()));
        }
    }
    hosted.video.reset();
    hosted.window.reset();
    suspended_.push_back(std::move(hosted_));
}

bool RemotePlay::suspendIdle(Hosted& hosted) {
    // In the player's own game a guest of a seat of its own says nothing of who plays here.
    if (!hosted.forGuest && playerSeat(hosted) == hosted.guests.end()) {
        return false;
    }
    const Clock::time_point now = Clock::now();
    const Clock::time_point played = lastPlayed(hosted).value_or(now);
    const std::chrono::minutes limit = hooks_.idleLimit();
    const stream::Idleness idleness = stream::idlenessOf(now - played, limit);
    if (idleness == stream::Idleness::Played ||
        (idleness == stream::Idleness::Warned && now - hosted.warned < warnEvery)) {
        return false;
    }
    if (idleness == stream::Idleness::Warned && hooks_.canSuspend(hosted.gameId)) {
        hosted.warned = now;
        const auto left = std::chrono::ceil<std::chrono::seconds>(limit - (now - played));
        for (const std::unique_ptr<Guest>& guest : hosted.guests) {
            if (guest->stream) {
                guest->watch.warn();
                guest->stream->send(
                    stream::PacketKind::Notice,
                    std::format("{} is idle and will be suspended in {} seconds. Any button keeps "
                                "it going",
                                hosted.title, left.count()));
            }
        }
        return false;
    }
    if (idleness == stream::Idleness::Warned || !hooks_.suspend(hosted.gameId)) {
        lucent::info("remote", "{} is idle, and cannot be suspended", hosted.title);
        for (const std::unique_ptr<Guest>& guest : hosted.guests) {
            guest->watch.begin(now);
        }
        return false;
    }
    lucent::info("remote", "nobody played {} for {} minutes", hosted.title, limit.count());
    for (const std::unique_ptr<Guest>& guest : hosted.guests) {
        if (guest->stream) {
            guest->stream->end(
                std::format("suspended, as nobody played for {} minutes", limit.count()));
            hosted.leftEmpty.left(guest->own, false);
            hold(hosted, *guest);
        }
    }
    return true;
}

void RemotePlay::followSuspended(std::span<const Suspended> suspended) {
    std::erase_if(suspended_, [&suspended](const std::unique_ptr<Hosted>& waiting) {
        return std::ranges::find(suspended, waiting->gameId, &Suspended::id) == suspended.end();
    });
    for (const Suspended& game : suspended) {
        if ((hosted_ && hosted_->gameId == game.id) ||
            std::ranges::find(suspended_, game.id, &Hosted::gameId) != suspended_.end()) {
            continue;
        }
        auto waiting = std::make_unique<Hosted>();
        waiting->gameId = game.id;
        waiting->title = game.title;
        waiting->profile = game.profile;
        waiting->launched = true;
        suspended_.push_back(std::move(waiting));
    }
}

void RemotePlay::resumedHere(const std::string& id) {
    const std::lock_guard lock{hostMutex_};
    const auto found = std::ranges::find(suspended_, id, &Hosted::gameId);
    if (found == suspended_.end()) {
        return;
    }
    const std::unique_ptr<Hosted> waiting = std::move(*found);
    suspended_.erase(found);
    if (waiting->forGuest && !waiting->guests.empty()) {
        const Guest& guest = *waiting->guests.front();
        const bool taken = hooks_.takeSeat(guest.input->seat());
        lucent::info("remote", "the player here resumes {} on {}'s pad {}{}", waiting->title,
                     guest.peer.name, guest.input->padNode(),
                     taken ? "" : ": no pad here plays it yet");
    }
}

lan::wire::Seats RemotePlay::seatsOf(const Hosted* hosted, bool suspended) const {
    lan::wire::Seats seats{.suspended = suspended};
    std::vector<std::string>& profiles = seats.profiles;
    const bool own = hosted == nullptr || !hosted->forGuest;
    seats.atHost = own && !suspended;
    if (own) {
        profiles.push_back(suspended ? hosted->profile : runningProfile_);
    }
    if (hosted != nullptr) {
        for (const std::unique_ptr<Guest>& guest : hosted->guests) {
            if (guest->linked) {
                profiles.push_back(guest->profile);
            }
            if (guest->own) {
                seats.atHost = false;
            }
            // A held seat is played by nobody.
            if (guest->stream) {
                seats.devices.push_back({.id = guest->peer.id, .name = guest->peer.name});
            }
        }
        seats.full = hosted->guests.size() >= maxGuests;
    }
    std::ranges::sort(profiles);
    const auto [gone, end] = std::ranges::unique(profiles);
    profiles.erase(gone, end);
    return seats;
}

void RemotePlay::publishSeats() {
    lan::wire::OpenGames open;
    if (!runningId_.empty()) {
        open.emplace(runningId_, seatsOf(hosted_.get(), false));
    }
    for (const std::unique_ptr<Hosted>& waiting : suspended_) {
        open.emplace(waiting->gameId, seatsOf(waiting.get(), true));
    }
    if (open != published_) {
        published_ = open;
        hooks_.seats(std::move(open));
    }
}

void RemotePlay::serviceHost(const library::Game* running, const std::string& profile,
                             std::span<const Suspended> suspended) {
    const std::lock_guard lock{hostMutex_};
    runningId_ = running != nullptr ? running->id : std::string{};
    runningTitle_ = running != nullptr ? running->title : std::string{};
    runningProfile_ = running != nullptr ? profile : std::string{};
    lapseAsks();
    followSuspended(suspended);
    publishSeats();
    if (!hosted_) {
        return;
    }
    Hosted& hosted = *hosted_;
    passAsks(hosted);
    if (hosted.forGuest && !hosted.launched && !hosted.guests.empty() &&
        !hosted.guests.front()->stream->ending()) {
        std::optional<library::Game> game = hooks_.find(hosted.gameId);
        if (game && !hosted.option.empty()) {
            library::runOn(*game, hosted.option);
        }
        Guest& first = *hosted.guests.front();
        if (!game) {
            first.stream->end("the game is no longer installed there");
        } else if (busy_) {
            first.stream->end("a game is already running there");
        } else {
            hosted.title = game->title;
            lucent::info("remote", "{} plays {} from here", first.peer.name, game->title);
            if (!hooks_.launch(*game, hosted.audio->environment(), hosted.profile,
                               playerScreenOf(hosted))) {
                first.stream->end("the game could not start there");
            } else {
                hosted.launched = true;
                hooks_.say(first.peer.name + " plays " + game->title + " from here", false);
                return;
            }
        }
    }
    if (hosted.starts && !hosted.launched) {
        if (runningId_ == hosted.gameId) {
            hosted.launched = true;
        } else if (Clock::now() > hosted.startsBy) {
            for (const std::unique_ptr<Guest>& guest : hosted.guests) {
                guest->stream->end("the game did not start there");
            }
        }
    }
    const bool factsDue = Clock::now() - hosted.factsSent >= factsEvery;
    if (hooks_.facts && factsDue) {
        hosted.factsSent = Clock::now();
        tellGuests(hosted, hooks_.facts());
    }
    tellCursor(hosted, factsDue);
    tellRumble(hosted);
    const bool held = hosted.starts ? !hosted.launched || !shown_ : hosted.forGuest && !shown_;
    if (held && !hosted.stage.empty() && Clock::now() - hosted.stageSent >= stageEvery) {
        hosted.stageSent = Clock::now();
        for (const std::unique_ptr<Guest>& guest : hosted.guests) {
            if (guest->stream) {
                guest->stream->send(stream::PacketKind::Stage, hosted.stage);
            }
        }
    }
    if (hosted.video) {
        hosted.video->hold(held);
        if (hosted.window) {
            hosted.video->game(hosted.window->size());
        }
        try {
            hosted.video->fit();
        } catch (const std::runtime_error& failure) {
            for (const std::unique_ptr<Guest>& guest : hosted.guests) {
                if (guest->stream) {
                    guest->stream->end(failure.what());
                }
            }
        }
    }
    // A launch that is taken runs, or waits for its saves, from that frame on.
    const bool on = !hosted.launched || hooks_.suspended(hosted.gameId) ||
                    (hosted.forGuest ? busy_.load() : runningId_ == hosted.gameId);
    if (!on) {
        for (const std::unique_ptr<Guest>& guest : hosted.guests) {
            if (guest->stream) {
                guest->stream->end("the game ended");
            }
        }
    }
    std::vector<std::pair<std::string, std::string>> left;
    for (auto it = hosted.guests.begin(); it != hosted.guests.end();) {
        Guest& guest = **it;
        if (!guest.stream) {
            if (on && !guest.kicked && !(guest.left && hosted.cannotWait) &&
                Clock::now() - guest.heldSince < seatHold) {
                ++it;
                continue;
            }
            lucent::info("remote", "the seat {} held in {} is free", guest.peer.name, hosted.title);
            it = free(hosted, it);
            continue;
        }
        const std::optional<std::string> over = guest.stream->over();
        if (!over) {
            ++it;
            continue;
        }
        const bool last =
            hosted.launched && (hosted.forGuest || playerSeat(hosted) != hosted.guests.end()) &&
            std::ranges::none_of(hosted.guests, [&guest](const std::unique_ptr<Guest>& other) {
                return other.get() != &guest && other->stream;
            });
        // A code is spent once, so a friend from Play online cannot come back to a held seat. The
        // seat of the player here needs no holding in a game that is suspended.
        if (on && !guest.kicked && !guest.online && guest.stream->dropped() &&
            !(guest.own && last)) {
            hosted.leftEmpty.left(guest.own, true);
            hold(hosted, guest);
            hooks_.say(guest.peer.name + " dropped out, and their seat is kept for them.", false);
            ++it;
            continue;
        }
        // The last player of a game started for a guest may come back to it.
        if (on && last && hosted.forGuest && !guest.kicked && !guest.online && !hosted.cannotWait) {
            lucent::info("remote", "{} left {}: {}", guest.peer.name, hosted.title, *over);
            hold(hosted, guest);
            guest.left = true;
            ++it;
            continue;
        }
        lucent::info("remote", "{} left {}: {}", (*it)->peer.name, hosted.title, *over);
        if (!(*it)->kicked && on) {
            left.emplace_back((*it)->peer.name, *over);
            hosted.leftEmpty.left((*it)->own, (*it)->stream->dropped());
        }
        it = free(hosted, it);
    }
    for (const auto& [name, why] : left) {
        hooks_.say(hosted.forGuest && hosted.guests.empty() && left.size() == 1
                       ? std::format("Remote play with {} ended: {}", name, why)
                       : name + " left",
                   false);
    }
    if (on) {
        followPlayers();
    }
    if (hosted_ && !hosted_->guests.empty()) {
        return;
    }
    if (on && hosted_ && hosted.launched &&
        hosted.leftEmpty.closes(hosted.forGuest, hosted.guests.size(), hosted.cannotWait)) {
        lucent::info("remote", "no one plays {} any more: closing it", hosted.title);
        hooks_.close(hosted.gameId);
    }
    for (Ask& ask : asks_) {
        if ((hosted.forGuest || !hosted_) && ask.verdict == Ask::Verdict::Waiting &&
            ask.gameId == hosted.gameId) {
            ask.verdict = Ask::Verdict::Declined;
            ask.why = hosted_ ? "the game ended there" : "it is suspended there";
            ask.at = Clock::now();
        }
    }
    hosted_.reset();
}

void RemotePlay::serviceGuest() {
    if (asking_) {
        if (waiting_->load() && !saidWaiting_) {
            saidWaiting_ = true;
            hooks_.say("Waiting for " + game_.hostName + " to let you in", false);
        }
        std::optional<Answer> answer;
        {
            const std::lock_guard lock{*answerMutex_};
            answer = std::exchange(*answer_, std::nullopt);
        }
        if (!answer) {
            return;
        }
        asking_ = false;
        waiting_->store(false);
        // The host gives up on a guest that does not join.
        if (std::exchange(cancelled_, false)) {
            return;
        }
        if (!answer->offer) {
            lucent::warn("remote", "{} does not stream {}: {}", game_.hostName, game_.title,
                         answer->error);
            hooks_.say(game_.hostName + " cannot stream " + game_.title + ": " + answer->error,
                       true);
            return;
        }
        const std::optional<stream::UdpAddress> host =
            stream::udpAddress(answer->offer->stream.address, answer->offer->stream.port);
        if (!host) {
            hooks_.say(game_.hostName + " is not at an IPv4 address", true);
            return;
        }
        priority_ = hooks_.priority ? hooks_.priority(game_) : stream::StreamPriority::Balanced;
        chooseFrameGen();
        try {
            video_ = std::make_unique<stream::GuestVideo>(pictures_, hooks_.pictureCame);
            speaker_ = hooks_.speaker ? hooks_.speaker() : nullptr;
            audio_ = std::make_unique<stream::GuestAudio>(
                [speaker = speaker_.get()](std::span<const float> samples) {
                    if (speaker != nullptr) {
                        speaker->feed(samples);
                    }
                });
            guest_ = std::make_unique<stream::GuestStream>(stream::GuestStream::Setup{
                .host = *host,
                .keys = std::move(answer->offer->keys),
                .video =
                    [video = video_.get()](const stream::wire::VideoPacket& packet,
                                           std::uint64_t receivedUs, std::int64_t hostAheadUs) {
                        return video->take(packet, receivedUs, hostAheadUs);
                    },
                .audio =
                    [sound = audio_.get()](const stream::wire::AudioPacket& packet,
                                           std::uint64_t receivedUs, std::int64_t hostAheadUs) {
                        sound->take(packet, receivedUs, hostAheadUs);
                    },
                .decoders = stream::decodableHere(),
                .way = online_ ? stream::LinkWay::Internet : stream::LinkWay::Lan,
                .port = online_ ? online_->port : std::uint16_t{0}});
            guest_->mapping(mapping_);
            // A new session's host sends uncapped.
            if (linkCap_ > 0) {
                guest_->capLink(linkCap_);
            }
            guest_->wantRate(hooks_.streamRate ? hooks_.streamRate(game_) : 0);
            guest_->prefer(priority_);
            video_->prefer(priority_);
            lucent::info("remote", "the stream prefers {}",
                         priority_ == stream::StreamPriority::Quality    ? "quality"
                         : priority_ == stream::StreamPriority::Fluidity ? "fluidity"
                                                                         : "a balance");
        } catch (const std::runtime_error& failure) {
            drop();
            lucent::warn("remote", "remote play cannot start: {}", failure.what());
            hooks_.say("Remote play couldn't start. " + ui::sentence(failure.what()), true);
            return;
        }
        joined_ = answer->offer->joined;
        // A seat taken over after the host's player allowed it comes as a join.
        const bool continued = answer->offer->continued || takingOver_;
        lucent::info("remote", "{} {} on {} at {}:{}", joined_ ? "joined" : "playing", game_.title,
                     game_.hostName, answer->offer->stream.address, answer->offer->stream.port);
        if (continued) {
            hooks_.say("Continued " + game_.title + " here", false);
        } else if (joined_) {
            hooks_.say("Joined " + game_.title + " on " + game_.hostName, false);
        }
        beginFrameGen();
        return;
    }
    gateFrameGen();
    serviceFrameGen();
    if (guest_) {
        if (video_->pyroWaveGivenUp()) {
            guest_->withdraw(stream::VideoCodec::PyroWave);
        }
        guest_->keepsUpWith(video_->framesPerSecondFit());
        fillSlowed();
        stream::StreamCounts counts = video_->counts();
        const stream::GuestStream::Timing timing = guest_->timing();
        counts.roundTripUs = timing.roundTripUs;
        counts.bytesPerSecond = timing.bytesPerSecond;
        if (std::optional<stream::StreamReading> reading =
                meter_.take(counts, stream::wire::nowMicros())) {
            reading_ = *reading;
        }
        if (const std::string notice = guest_->takeNotice(); !notice.empty()) {
            hooks_.say(notice, false);
        }
        if (const std::optional<std::string> over = guest_->over()) {
            hooks_.say(game_.title + " on " + game_.hostName + ": " + *over, !pictured_);
            drop();
        }
    }
}

void RemotePlay::settingsChanged() {
    if (!guest_ || !chooseFrameGen()) {
        return;
    }
    lucent::info("framegen", "the stream's frame generation is now: {}",
                 settings::frameGenSummary(generation_));
    stopFrameGen();
    beginFrameGen();
}

bool RemotePlay::chooseFrameGen() {
    // A build with no generator has no frame generation settings to follow.
    const bool generates = RemoteFrameGen::built();
    const bool fills = generates && hooks_.fillsSlowed && hooks_.fillsSlowed(game_);
    settings::FrameGenSettings chosen =
        generates && hooks_.frameGen ? hooks_.frameGen(game_) : settings::FrameGenSettings{};
    if (priority_ == stream::StreamPriority::Quality && fills &&
        chosen.mode == settings::FrameGenMode::Off) {
        // The host sends fewer frames to keep the picture whole; openSU's generator fills them
        // while they come short of the display's rate.
        chosen = settings::FrameGenSettings{.mode = settings::FrameGenMode::Adaptive,
                                            .generator = settings::FrameGenGenerator::OpenSU};
    }
    if (guest_ && chosen == chosen_ && fills == fillsSlowed_) {
        return false;
    }
    chosen_ = chosen;
    generation_ = chosen;
    fillsSlowed_ = fills;
    return true;
}

void RemotePlay::beginFrameGen() {
    // Adaptive generation waits for the stream to fall short of its target.
    gated_ = generation_.mode == settings::FrameGenMode::Adaptive;
    shortfall_ = {};
    if (generation_.mode == settings::FrameGenMode::Fixed) {
        engageFrameGen();
    }
}

void RemotePlay::stopFrameGen() {
    frameGen_.reset();
    filling_ = false;
    modulesAsked_ = false;
    frameGenOff_.clear();
    video_->setMemory(pictures_);
}

void RemotePlay::engageFrameGen() {
    if (generation_.generator == settings::FrameGenGenerator::OpenSU) {
        startFrameGen(std::string{}, {}, OPENSU_DISPLAY_NAME);
        return;
    }
    // A slot of this session's own, so an answer to an earlier one lands elsewhere.
    modules_ =
        std::make_shared<std::optional<std::pair<std::optional<std::string>, std::string>>>();
    modulesAsked_ = hooks_.frameGenModules &&
                    hooks_.frameGenModules(
                        game_.hostId, [mutex = modulesMutex_, answer = modules_](
                                          std::optional<std::string> modules, std::string error) {
                            const std::lock_guard lock{*mutex};
                            *answer = std::pair{std::move(modules), std::move(error)};
                        });
    if (!modulesAsked_) {
        frameGenOff_ = "LAN is off or busy";
        lucent::warn("framegen", "frame generation is off: cannot ask {} for its shaders",
                     game_.hostName);
    }
}

void RemotePlay::gateFrameGen() {
    if (!gated_ || !video_ || refreshNs_ == 0) {
        return;
    }
    constexpr double thousand = 1000.0;
    const double target = generation_.targetThousandths != 0
                              ? generation_.targetThousandths / thousand
                              : 1e9 / static_cast<double>(refreshNs_);
    const double real = video_->framesPerSecond();
    switch (shortfall_.take(real, target - generation_.toleranceThousandths / thousand,
                            static_cast<double>(stream::wire::nowMicros()))) {
    case stream::RateShortfall::Verdict::Holds:
        return;
    case stream::RateShortfall::Verdict::FellShort:
        lucent::info("framegen",
                     "the stream comes at {:.1f} fps against a target of {:.1f}: generating", real,
                     target);
        engageFrameGen();
        return;
    case stream::RateShortfall::Verdict::MetAgain:
        lucent::info("framegen", "the stream comes at {:.1f} fps again: generation stops", real);
        stopFrameGen();
        return;
    }
}

void RemotePlay::serviceFrameGen() {
    if (!modulesAsked_ || !guest_) {
        return;
    }
    std::optional<std::pair<std::optional<std::string>, std::string>> answer;
    {
        const std::lock_guard lock{*modulesMutex_};
        answer = std::exchange(*modules_, std::nullopt);
    }
    if (!answer) {
        return;
    }
    modulesAsked_ = false;
    startFrameGen(std::move(answer->first), std::move(answer->second),
                  game_.hostName + "'s shaders");
}

void RemotePlay::fillSlowed() {
    const SlowFill step =
        slowFill({.allowed = fillsSlowed_,
                  .running = frameGen_ != nullptr,
                  .filling = filling_,
                  .otherwiseBusy = modulesAsked_ || gated_ || !frameGenOff_.empty(),
                  .framesPerSecond = video_->framesPerSecondFit()});
    if (step == SlowFill::Stop) {
        lucent::info("framegen", "the stream comes at its full rate again: generation stops");
        stopFrameGen();
        return;
    }
    if (step != SlowFill::Start) {
        return;
    }
    generation_ = settings::FrameGenSettings{.mode = settings::FrameGenMode::Adaptive,
                                             .generator = settings::FrameGenGenerator::OpenSU};
    startFrameGen(std::string{}, {}, OPENSU_DISPLAY_NAME ", since the stream slowed");
    filling_ = frameGen_ != nullptr;
}

void RemotePlay::startFrameGen(std::optional<std::string> packed, std::string why,
                               const std::string& by) {
    if (packed) {
        frameGen_ = RemoteFrameGen::open(generation_, *packed, *video_, hooks_.pictureCame, why);
    }
    if (!frameGen_) {
        frameGenOff_ = why;
        lucent::warn("framegen", "frame generation for {} is off: {}", game_.title, why);
        hooks_.say("Frame generation is off. " + ui::sentence(why), true);
        return;
    }
    lucent::info("framegen", "frame generation for {} by {}", game_.title, by);
    // A generator that cannot read the decoder's memory takes its pictures read back.
    if (!frameGen_->takesGpuPictures()) {
        video_->setMemory(stream::PictureMemory::Cpu);
    }
    // A screen that imports no picture takes the generated frames read back too.
    if (pictures_ == stream::PictureMemory::Cpu) {
        frameGen_->readBack();
    }
}

void RemotePlay::drop() {
    gated_ = false;
    filling_ = false;
    frameGen_.reset();
    frameGenOff_.clear();
    modulesAsked_ = false;
    guest_.reset();
    audio_.reset();
    speaker_.reset();
    video_.reset();
    online_.reset();
    joined_ = false;
    pictured_ = false;
    meter_ = {};
    reading_.reset();
}

void RemotePlay::tellGuests(Hosted& hosted, const GameFacts& facts) {
    if (hosted.forGuest && hosted.audio) {
        // Steam starts its games itself, so they miss the sink's environment.
        if (const std::optional<library::Game> game = hooks_.find(hosted.gameId)) {
            hosted.audio->adopt([&hint = game->processHint](launch::ProcessId pid) {
                return launch::ProcessTree::inTreeMatching(pid, hint);
            });
        }
    }
    const stream::PictureSize picture = facts.picture;
    const bool lowRes = picture.width > 0 && picture.height > 0 &&
                        std::max(picture.width, picture.height) <= lowResSide;
    if (hosted.forGuest && lowRes && hosted.video && picture != hosted.native) {
        lucent::info("remote", "a {}x{} picture goes at its own size", picture.width,
                     picture.height);
        hosted.native = picture;
        hooks_.nativeWindow();
        hosted.video->native(picture);
    }
    for (const std::unique_ptr<Guest>& guest : hosted.guests) {
        if (!guest->stream) {
            continue;
        }
        if (!facts.panel.empty()) {
            guest->stream->send(stream::PacketKind::Panel, facts.panel);
        }
        if (facts.runner) {
            const float shape = hosted.native.width > 0 ? facts.aspect : 0.0F;
            guest->stream->send(
                stream::PacketKind::Shape,
                std::format("{} {}", std::lround(shape * 10000.0F), facts.nearest ? 1 : 0));
        }
    }
}

void RemotePlay::tellCursor(Hosted& hosted, bool again) {
    if (!hosted.window) {
        return;
    }
    const bool hidden = hosted.window->hidesCursor();
    if (hidden == hosted.cursorHidden && !again) {
        return;
    }
    if (hidden != hosted.cursorHidden) {
        lucent::info("remote", "the game {} its cursor", hidden ? "hides" : "shows");
    }
    hosted.cursorHidden = hidden;
    for (const std::unique_ptr<Guest>& guest : hosted.guests) {
        if (guest->stream && guest->withKeys) {
            guest->stream->send(stream::PacketKind::Pointer, hidden ? "1" : "0");
        }
    }
}

void RemotePlay::tellRumble(Hosted& hosted) {
    const auto now = std::chrono::steady_clock::now();
    for (const std::unique_ptr<Guest>& guest : hosted.guests) {
        if (!guest->stream || !guest->input) {
            continue;
        }
        for (const gamepad::Rumble& rumble : guest->input->takeRumble()) {
            guest->rumble.take(rumble);
            if (const std::optional<stream::wire::Rumble> due = guest->rumble.due(now)) {
                guest->stream->send(stream::PacketKind::Rumble, stream::wire::write(*due));
            }
        }
        if (const std::optional<stream::wire::Rumble> due = guest->rumble.due(now)) {
            guest->stream->send(stream::PacketKind::Rumble, stream::wire::write(*due));
        }
    }
}

std::vector<gamepad::Rumble> RemotePlay::takeRumble() {
    return guest_ ? guest_->takeRumble() : std::vector<gamepad::Rumble>{};
}

std::optional<bool> RemotePlay::nearest() const {
    return guest_ ? guest_->nearest() : std::nullopt;
}

float RemotePlay::shape() const {
    return guest_ ? guest_->shape() : 0.0F;
}

bool RemotePlay::pointerHidden() const {
    return guest_ && guest_->pointerHidden();
}

std::string RemotePlay::panel() const {
    return guest_ ? guest_->panel() : std::string{};
}

void RemotePlay::showsIn(int width, int height) {
    if (guest_) {
        // A smaller picture asked for is upscaled here.
        const double scale = video_ ? video_->scaleFit() : 1.0;
        guest_->showsIn(static_cast<int>(width * scale), static_cast<int>(height * scale));
    }
}

void RemotePlay::input(const stream::wire::PadState& pad,
                       const std::optional<stream::wire::PadMotion>& motion,
                       const stream::wire::KeyState& keys, const stream::wire::MouseState& mouse) {
    if (guest_) {
        guest_->pad(pad);
        if (motion) {
            guest_->motion(*motion);
        }
        guest_->keys(keys);
        guest_->mouse(mouse);
    }
}

void RemotePlay::capLink(std::uint64_t bitsPerSecond) {
    linkCap_ = bitsPerSecond;
    if (guest_) {
        guest_->capLink(bitsPerSecond);
    }
    lucent::info("remote", "a test run caps the link at {} bit/s", bitsPerSecond);
}

void RemotePlay::readPicturesBack() {
    pictures_ = stream::PictureMemory::Cpu;
    if (video_) {
        video_->setMemory(stream::PictureMemory::Cpu);
    }
    if (frameGen_) {
        frameGen_->readBack();
    }
}

std::optional<std::uint64_t> RemotePlay::pictureDue(std::uint64_t nowUs, std::uint64_t refreshNs) {
    if (!video_) {
        return std::nullopt;
    }
    refreshNs_ = refreshNs;
    if (frameGen_ && frameGen_->failed()) {
        frameGen_.reset();
        filling_ = false;
        frameGenOff_ = "it failed, and the log says why";
        hooks_.say("Frame generation stopped", true);
    }
    return frameGen_ ? frameGen_->dueUs(refreshNs)
                     : video_->dueUs(nowUs, refreshNs / nanosPerMicro);
}

bool RemotePlay::fillsRefresh(std::chrono::nanoseconds refresh) const {
    return video_ &&
           video_->framesPerSecond() * std::chrono::duration<double>{refresh}.count() > nearRefresh;
}

std::optional<stream::GuestVideo::Frame> RemotePlay::takePicture(std::uint64_t nowUs,
                                                                 std::uint64_t refreshNs) {
    if (!video_) {
        return std::nullopt;
    }
    // The generator takes the frames itself as they are decoded.
    std::optional<stream::GuestVideo::Frame> frame =
        frameGen_ ? frameGen_->present(nowUs, refreshNs) : video_->takeFrame(nowUs);
    pictured_ = pictured_ || frame.has_value();
    return frame;
}

void RemotePlay::passed(std::uint64_t beganUs, std::uint64_t acquiredUs,
                        std::uint64_t submittedUs) {
    if (video_) {
        video_->passed(beganUs, acquiredUs, submittedUs);
    }
}

void RemotePlay::presented(std::uint32_t number, std::uint64_t submittedUs, bool drawn) {
    if (video_) {
        video_->presented(number, submittedUs, drawn);
    }
}

std::optional<stream::GuestVideo::Frame> RemotePlay::picture() const {
    if (video_) {
        return video_->lastDecoded();
    }
    const std::lock_guard lock{hostMutex_};
    if (!hosted_ || !hosted_->video) {
        return std::nullopt;
    }
    std::optional<std::pair<std::uint32_t, stream::Picture>> sent = hosted_->video->lastSent();
    if (!sent) {
        return std::nullopt;
    }
    return stream::GuestVideo::Frame{
        .number = sent->first, .picture = std::move(sent->second), .capturedUs = 0, .decodedUs = 0};
}

RemotePlay::Glance RemotePlay::glance() const {
    Glance glance;
    if (asking_) {
        glance.state = waiting_->load() ? "waiting" : "asking";
        glance.peer = game_.hostName;
    } else if (guest_) {
        const stream::GuestStream::Timing timing = guest_->timing();
        glance.state = "playing";
        glance.peer = game_.hostName;
        glance.roundTripUs = timing.roundTripUs;
        glance.bytesPerSecond = timing.bytesPerSecond;
        glance.video = video_->summary();
        if (frameGen_) {
            glance.video += " " + frameGen_->summary();
        } else if (gated_ && !shortfall_.isShort()) {
            glance.video += std::format(" framegen waits: the stream comes at {:.1f} fps",
                                        video_ ? video_->framesPerSecond() : 0.0);
        } else if (!frameGenOff_.empty()) {
            glance.video += " framegen off: " + frameGenOff_;
        }
        glance.audio = audio_->summary();
    }
    const std::lock_guard lock{hostMutex_};
    for (const Ask& ask : asks_) {
        if (ask.verdict == Ask::Verdict::Waiting) {
            glance.asking = ask.peer.name;
            break;
        }
    }
    if (glance.state.empty() && hosted_) {
        glance.state = "hosting";
        glance.guests = hosted_->guests.size();
        std::vector<std::string> names;
        for (const std::unique_ptr<Guest>& guest : hosted_->guests) {
            names.push_back(guest->peer.name);
            if (!guest->stream) {
                ++glance.held;
                continue;
            }
            if (!glance.video.empty()) {
                glance.video += " | ";
            }
            glance.video += guest->peer.name + ": " + guest->stream->linkSummary();
        }
        glance.peer = listOf(names);
    }
    return glance;
}

} // namespace opensu::app
