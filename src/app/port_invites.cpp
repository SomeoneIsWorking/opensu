#include "port_invites.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "library/titles.hpp"
#include "lucent/log.h"
#include "remote_play.hpp"
#include "ui/size_text.hpp"

namespace opensu::app {
namespace {

/// Of another's title, as shown.
constexpr std::size_t mostTitle = 80;
/// The games folders are read well within it.
constexpr std::chrono::seconds longestInstall{60};

/// The title both sides know a port's game by.
const std::string& gameTitleOf(const library::Game& game) {
    return game.versionOf.empty() ? game.title : game.versionOf;
}

} // namespace

void PortInvites::send(const lan::Peer& peer, const library::Game& game, const std::string& code) {
    lan::wire::PortInvitation invitation{
        .title = gameTitleOf(game), .port = game.portName, .code = code};
    hooks_.give(game, invitation);
    const lan::wire::Given& given = invitation.given;
    const bool told = hooks_.send(peer.id, invitation,
                                  [refusals = refusals_, name = peer.name](const std::string& why) {
                                      const std::lock_guard lock{refusals->mutex};
                                      refusals->texts.push_back(name + " cannot join: " + why);
                                  });
    if (!told) {
        hooks_.say("Cannot invite " + peer.name + " now: LAN is off or busy", true);
        return;
    }
    lucent::info("ports", "invited {} to {}, with {} files", peer.name, game.title, given.files);
    hooks_.say("Invited " + peer.name + " to " + game.title +
                   (given.files == 0 ? "" : ", with " + ui::sizeText(given.bytes) + " for it"),
               false);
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
    joinInstalled();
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
            const bool gone = !gameOf(one.invitation) && !absence(one.invitation).empty();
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
                       (port.empty() ? "" : " (" + port + ")") + ", which is not installed here" +
                       absence(one.invitation),
                   true);
    }
}

std::string PortInvites::absence(const lan::wire::PortInvitation& invitation) const {
    if (invitation.program.given.id.empty()) {
        return ".";
    }
    const std::string why = hooks_.refusal(invitation.program);
    return why.empty() ? why : ". It cannot come from there: " + why;
}

std::optional<PortInvites::Waiting> PortInvites::next() const {
    const std::lock_guard lock{mutex_};
    if (received_.empty()) {
        return std::nullopt;
    }
    const Received& first = received_.front();
    return Waiting{.peer = first.peer,
                   .title = lan::shownName(first.invitation.title, mostTitle),
                   .given = first.invitation.given,
                   .port = gameOf(first.invitation) ? lan::wire::Given{}
                                                    : first.invitation.program.given};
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
    if (!join) {
        return;
    }
    if (const std::optional<library::Game> game = gameOf(taken->invitation)) {
        this->join(*taken, *game);
        return;
    }
    const lan::wire::PortProgram& program = taken->invitation.program;
    hooks_.take(taken->peer, program.given, lan::shownName(taken->invitation.title, mostTitle),
                "port " + library::titleKey(program.name), true,
                [this, invited = *taken](const std::filesystem::path& arrived) {
                    const std::string why = hooks_.install(arrived, invited.invitation.program);
                    if (!why.empty()) {
                        hooks_.say("Cannot join " + invited.peer.name + ": " + why, true);
                        return;
                    }
                    installing_.emplace(invited).at = Clock::now();
                });
}

void PortInvites::joinInstalled() {
    if (!installing_) {
        return;
    }
    if (const std::optional<library::Game> game = gameOf(installing_->invitation)) {
        const Received invited = *installing_;
        installing_.reset();
        join(invited, *game);
    } else if (Clock::now() - installing_->at > longestInstall) {
        hooks_.say(lan::shownName(installing_->invitation.title, mostTitle) +
                       " came, but does not show as the game of the invitation",
                   true);
        installing_.reset();
    }
}

void PortInvites::join(const Received& invited, const library::Game& game) {
    if (invited.invitation.given.id.empty()) {
        hooks_.join(game, invited.invitation.code, {});
        return;
    }
    hooks_.take(invited.peer, invited.invitation.given, game.title, game.id, false,
                [this, game, code = invited.invitation.code](const std::filesystem::path& folder) {
                    hooks_.join(game, code, folder);
                });
}

} // namespace opensu::app
