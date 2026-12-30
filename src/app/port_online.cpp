#include "port_online.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "online_screen.hpp"
#include "secrets/secret.hpp"
#include "ui/entry_screen.hpp"

namespace opensu::app {
namespace {

using port::Go;
using port::Online;

constexpr std::string_view codeCardId = "port-online/code";
constexpr const char* hostId = "port-online/host";
constexpr const char* joinId = "port-online/join";
constexpr const char* leaveId = "port-online/leave";
constexpr std::string_view invitePrefix = "port-online/invite/";
/// A port's code is its own, so only what no code needs is cut.
constexpr std::size_t mostCodeBytes = 1024;

/// `draft` without the space a chat app adds around it; the draft is wiped.
std::string takeCode(std::string& draft) {
    const auto space = [](char letter) {
        return std::isspace(static_cast<unsigned char>(letter)) != 0;
    };
    const auto from = std::ranges::find_if_not(draft, space);
    const auto to = std::find_if_not(draft.rbegin(), std::make_reverse_iterator(from), space);
    std::string code{from, to.base()};
    secrets::wipe(draft);
    draft.clear();
    return code;
}

std::string playersText(int players) {
    return std::to_string(players) + (players == 1 ? " player" : " players");
}

} // namespace

PortOnline::PortOnline(gpu2d::ui::Navigator& navigator, gpu2d::ui::Typesetter& codeText,
                       audio::SdlSoundPlayer& sounds, PortSession& ports, KeyboardPad& keyboard,
                       Hooks hooks)
    : navigator_{navigator}, codeText_{codeText}, sounds_{sounds}, ports_{ports},
      keyboard_{keyboard}, hooks_{std::move(hooks)} {
}

void PortOnline::offer(const library::Game& game) {
    if (ports_.online(game)) {
        open(game);
        return;
    }
    sounds_.play(audio::Effect::Open);
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    choices.push_back(
        {.label = "Cancel", .chosen = {}, .kind = gpu2d::ui::ButtonKind::Normal, .exits = true});
    choices.push_back({.label = "Join a friend",
                       .chosen =
                           [this, game = game] {
                               askCode(game);
                           },
                       .kind = gpu2d::ui::ButtonKind::Normal,
                       .exits = false});
    choices.push_back({.label = "Host a game",
                       .chosen =
                           [this, game = game] {
                               go(game, {.way = Go::Way::Host, .code = {}});
                           },
                       .kind = gpu2d::ui::ButtonKind::Primary,
                       .exits = false});
    navigator_.push(std::make_unique<gpu2d::ui::Dialog>(
        "Play " + game.title + " online?",
        "The host gets a code to send to the friend, who joins with it. The game connects the two "
        "machines itself, and each may see the other's public IP address, which shows roughly "
        "where it is. Only for playing with someone trusted.",
        std::move(choices), 2));
}

void PortOnline::go(const library::Game& game, const Go& go) {
    if (!ports_.go(game, go)) {
        hooks_.start(game, go);
    }
}

void PortOnline::join(const library::Game& game, std::string code, std::filesystem::path given) {
    go(game, {.way = Go::Way::Join, .code = std::move(code), .given = std::move(given)});
}

void PortOnline::askCode(const library::Game& game) {
    joining_ = game;
    codeDraft_.clear();
    navigator_.push(
        std::make_unique<ui::EntryScreen>(ui::Entry{.id = std::string{codeCardId},
                                                    .title = "Join a friend",
                                                    .note = "Paste the code the friend sent.",
                                                    .label = "Code",
                                                    .placeholder = {},
                                                    .secret = false,
                                                    .mostBytes = mostCodeBytes,
                                                    .text = [this]() -> const std::string& {
                                                        return codeDraft_;
                                                    },
                                                    .changed =
                                                        [this](std::string text) {
                                                            codeDraft_ = std::move(text);
                                                        },
                                                    .submitted =
                                                        [this] {
                                                            submitCode();
                                                        },
                                                    .cancelled =
                                                        [this] {
                                                            closeCode();
                                                        }}));
}

void PortOnline::submitCode() {
    std::string code = takeCode(codeDraft_);
    if (code.empty()) {
        hooks_.say("No code was entered", true);
        return;
    }
    const std::optional<library::Game> game = std::exchange(joining_, std::nullopt);
    closeCode();
    if (game) {
        join(*game, std::move(code));
    }
}

void PortOnline::closeCode() {
    keyboard_.close();
    closeScreen(codeCardId);
}

void PortOnline::closeScreen(std::string_view id) {
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (screen->id() == id) {
            navigator_.closeFrom(*screen);
            break;
        }
    }
}

std::optional<std::string> PortOnline::standing(const library::Game& game) const {
    const std::optional<Online> online = ports_.online(game);
    if (!online) {
        return std::nullopt;
    }
    switch (online->state) {
    case Online::State::Waiting:
        return "Waiting";
    case Online::State::Connecting:
        return "Connecting";
    case Online::State::Playing:
        return playersText(online->players);
    case Online::State::Idle:
    case Online::State::Ended:
        break;
    }
    return std::string{};
}

void PortOnline::open(const library::Game& game) {
    if (isOpen()) {
        return;
    }
    game_ = game;
    replyDraft_.clear();
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<OnlineScreen>(*this, codeText_));
}

bool PortOnline::isOpen() const {
    return game_.has_value();
}

void PortOnline::service() {
    if (game_ && !ports_.online(*game_)) {
        close();
    }
}

OnlineCard::Page PortOnline::shown() const {
    Page page{.title = "Play online", .note = {}, .code = {}, .over = true, .listing = {}};
    const std::optional<Online> online = game_ ? ports_.online(*game_) : std::nullopt;
    if (!online) {
        return page;
    }
    page.code = online->code;
    const bool given = !online->code.empty();
    switch (online->state) {
    case Online::State::Idle:
    case Online::State::Ended:
        page.code.clear();
        page.title = online->failure.empty() ? page.title : "No game";
        page.note = online->failure.empty()
                        ? "The host gets a code to send to the friend, who joins with it."
                        : online->failure;
        page.offers = {{.id = hostId, .label = "Host a game"},
                       {.id = joinId, .label = "Join a friend"}};
        return page;
    case Online::State::Waiting:
        page.title = given ? "Send this code to a friend" : page.title;
        page.note = given ? "The friend joins with it. If the friend gets a reply code to send "
                            "back, paste it below."
                          : "The game is making the code...";
        if (given) {
            page.reply = {.label = "The friend's reply code",
                          .placeholder = "Only if the friend gets one to send"};
        }
        break;
    case Online::State::Connecting:
        page.title = given ? "Send this code back to the host" : page.title;
        page.note = given ? "The host pastes it on their screen, and this one keeps waiting."
                          : "Connecting...";
        break;
    case Online::State::Playing:
        page.note = playersText(online->players) + " in the game." +
                    (given ? " One more friend can join with this code." : "");
        break;
    }
    if (given && online->state != Online::State::Connecting) {
        for (const lan::Peer& peer : hooks_.peers()) {
            page.offers.push_back(
                {.id = std::string{invitePrefix} + peer.id, .label = "Invite " + peer.name});
        }
    }
    page.offers.push_back({.id = leaveId, .label = "Leave the online game", .ends = true});
    return page;
}

void PortOnline::submitReply() {
    std::string code = takeCode(replyDraft_);
    if (game_ && !code.empty()) {
        join(*game_, std::move(code));
    }
}

void PortOnline::copyCode() {
    if (const std::optional<Online> online = game_ ? ports_.online(*game_) : std::nullopt) {
        hooks_.copy(online->code);
        hooks_.say("Copied", false);
    }
}

void PortOnline::act(const std::string& offer) {
    if (!game_) {
        return;
    }
    if (offer.starts_with(invitePrefix)) {
        const std::vector<lan::Peer> peers = hooks_.peers();
        const auto peer =
            std::ranges::find(peers, offer.substr(invitePrefix.size()), &lan::Peer::id);
        const std::optional<Online> online = ports_.online(*game_);
        if (peer != peers.end() && online && !online->code.empty()) {
            hooks_.invite(*peer, *game_, online->code);
        }
    } else if (offer == joinId) {
        askCode(*game_);
    } else {
        go(*game_, {.way = offer == hostId ? Go::Way::Host : Go::Way::Leave, .code = {}});
    }
}

void PortOnline::close() {
    closeCode();
    game_.reset();
    secrets::wipe(replyDraft_);
    replyDraft_.clear();
    closeScreen(OnlineScreen::screenId);
}

} // namespace opensu::app
