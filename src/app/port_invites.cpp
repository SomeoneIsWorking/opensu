#include "port_invites.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "library/titles.hpp"
#include "lucent/log.h"
#include "remote_play.hpp"

namespace opensu::app {
namespace {

/// Of another's title, as shown.
constexpr std::size_t mostTitle = 80;

/// The title both sides know a port's game by.
const std::string& gameTitleOf(const library::Game& game) {
    return game.versionOf.empty() ? game.title : game.versionOf;
}

} // namespace

void PortInvites::send(const lan::Peer& peer, const library::Game& game, const std::string& code) {
    const bool told =
        hooks_.send(peer.id, {.title = gameTitleOf(game), .port = game.portName, .code = code},
                    [refusals = refusals_, name = peer.name](const std::string& why) {
                        const std::lock_guard lock{refusals->mutex};
                        refusals->texts.push_back(name + " cannot join: " + why);
                    });
    if (!told) {
        hooks_.say("Cannot invite " + peer.name + " now: LAN is off or busy", true);
        return;
    }
    lucent::info("ports", "invited {} to {}", peer.name, game.title);
    hooks_.say("Invited " + peer.name + " to " + game.title, false);
}

void PortInvites::received(const lan::Peer& peer, const lan::wire::PortInvitation& invitation) {
    const std::lock_guard lock{mutex_};
    std::erase_if(received_, [&peer](const Received& earlier) {
        return earlier.peer.id == peer.id;
    });
    received_.push_back({.peer = peer, .invitation = invitation, .at = Clock::now()});
    lucent::info("ports", "{} invites this " OPENSU_DISPLAY_NAME " to {}", peer.name,
                 invitation.title);
}

std::optional<library::Game>
PortInvites::gameOf(const lan::wire::PortInvitation& invitation) const {
    const std::vector<library::Game>& games = hooks_.games();
    const auto found = std::ranges::find_if(games, [&invitation](const library::Game& game) {
        return game.installed && game.onlinePlayers > 1 && game.portName == invitation.port &&
               library::titleKey(gameTitleOf(game)) == library::titleKey(invitation.title);
    });
    return found == games.end() ? std::nullopt : std::optional{*found};
}

void PortInvites::service() {
    std::vector<std::string> refused;
    {
        const std::lock_guard lock{refusals_->mutex};
        refused.swap(refusals_->texts);
    }
    for (const std::string& text : refused) {
        hooks_.say(text, true);
    }
    std::vector<Received> absent;
    {
        const std::lock_guard lock{mutex_};
        std::erase_if(received_, [now = Clock::now()](const Received& one) {
            return now - one.at > RemotePlay::askPatience;
        });
        std::erase_if(received_, [this, &absent](const Received& one) {
            const bool gone = !gameOf(one.invitation);
            if (gone) {
                absent.push_back(one);
            }
            return gone;
        });
    }
    for (const Received& one : absent) {
        const std::string port = lan::shownName(one.invitation.port);
        hooks_.say(one.peer.name + " invites to " +
                       lan::shownName(one.invitation.title, mostTitle) +
                       (port.empty() ? "" : " (" + port + ")") + ", which is not installed here",
                   true);
    }
}

std::optional<PortInvites::Waiting> PortInvites::next() const {
    const std::lock_guard lock{mutex_};
    return received_.empty()
               ? std::nullopt
               : std::optional{Waiting{
                     .peer = received_.front().peer,
                     .title = lan::shownName(received_.front().invitation.title, mostTitle)}};
}

void PortInvites::answer(const std::string& peerId, bool join) {
    std::optional<Received> taken;
    {
        const std::lock_guard lock{mutex_};
        const auto found = std::ranges::find_if(received_, [&peerId](const Received& one) {
            return one.peer.id == peerId;
        });
        if (found == received_.end()) {
            return;
        }
        taken = std::move(*found);
        received_.erase(found);
    }
    if (const std::optional<library::Game> game = join ? gameOf(taken->invitation) : std::nullopt) {
        hooks_.join(*game, taken->invitation.code);
    }
}

} // namespace opensu::app
