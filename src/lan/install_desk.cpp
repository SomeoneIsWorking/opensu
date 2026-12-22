#include "install_desk.hpp"

#include <algorithm>
#include <utility>

#include "lucent/log.h"

namespace opensu::lan {

InstallDesk::Ask* InstallDesk::find(std::string_view game) {
    const auto found = std::ranges::find_if(asks_, [game](const Ask& ask) {
        return ask.status.game == game && !wire::isOver(ask.status.stage);
    });
    return found == asks_.end() ? nullptr : &*found;
}

InstallDesk::Ask* InstallDesk::findOf(const Peer& peer, std::string_view game) {
    Ask* const found = find(game);
    return found != nullptr && found->peerId == peer.id ? found : nullptr;
}

bool InstallDesk::ask(const Peer& peer, const std::string& game, std::string& refusal) {
    const std::lock_guard lock{mutex_};
    if (const Ask* const under = find(game)) {
        if (under->peerId == peer.id) {
            return true;
        }
        refusal = "another device already asked for it to be installed here";
        return false;
    }
    std::erase_if(asks_, [&](const Ask& ask) {
        return ask.peerId == peer.id && ask.status.game == game;
    });
    asks_.push_back(Ask{.peerId = peer.id, .status = wire::InstallStatus{.game = game}});
    orders_.push_back(Order{.kind = Order::Kind::Install, .game = game, .by = peer.name});
    lucent::info("lan", "{} asks to install {} here", peer.name, game);
    return true;
}

bool InstallDesk::cancel(const Peer& peer, const std::string& game) {
    const std::lock_guard lock{mutex_};
    if (findOf(peer, game) == nullptr) {
        return false;
    }
    orders_.push_back(Order{.kind = Order::Kind::Cancel, .game = game, .by = peer.name});
    lucent::info("lan", "{} cancels its install of {} here", peer.name, game);
    return true;
}

bool InstallDesk::answer(const Peer& peer, const wire::LicenceAnswer& answer) {
    const std::lock_guard lock{mutex_};
    Ask* const under = findOf(peer, answer.game);
    if (under == nullptr || under->status.stage != wire::InstallStage::Licence || under->answered) {
        return false;
    }
    under->answered = true;
    orders_.push_back(Order{.kind = answer.accept ? Order::Kind::Accept : Order::Kind::Decline,
                            .game = answer.game,
                            .by = peer.name});
    return true;
}

std::vector<wire::InstallStatus> InstallDesk::standing(const Peer& peer,
                                                       const wire::InstallsSeen& seen) {
    const std::lock_guard lock{mutex_};
    std::erase_if(asks_, [&](const Ask& ask) {
        return ask.peerId == peer.id && wire::isOver(ask.status.stage) &&
               std::ranges::find(seen.games, ask.status.game) != seen.games.end();
    });
    std::vector<wire::InstallStatus> standing;
    for (const Ask& ask : asks_) {
        if (ask.peerId == peer.id) {
            standing.push_back(ask.status);
        }
    }
    return standing;
}

std::vector<InstallDesk::Order> InstallDesk::take(Clock::time_point now) {
    const std::lock_guard lock{mutex_};
    for (Ask& ask : asks_) {
        if (ask.status.stage == wire::InstallStage::Licence && !ask.answered &&
            now - ask.licenceSince > licencePatience) {
            ask.answered = true;
            orders_.push_back(
                Order{.kind = Order::Kind::Decline, .game = ask.status.game, .by = {}});
            lucent::info("lan", "nobody answered the licence agreement of {}: declined",
                         ask.status.game);
        }
    }
    return std::exchange(orders_, {});
}

std::vector<std::string> InstallDesk::live() const {
    const std::lock_guard lock{mutex_};
    std::vector<std::string> games;
    for (const Ask& ask : asks_) {
        if (!wire::isOver(ask.status.stage)) {
            games.push_back(ask.status.game);
        }
    }
    return games;
}

bool InstallDesk::asked(std::string_view game) const {
    const std::lock_guard lock{mutex_};
    return std::ranges::any_of(asks_, [game](const Ask& ask) {
        return ask.status.game == game && !wire::isOver(ask.status.stage);
    });
}

void InstallDesk::report(wire::InstallStatus status, Clock::time_point now) {
    const std::lock_guard lock{mutex_};
    Ask* const under = find(status.game);
    if (under == nullptr) {
        return;
    }
    if (status.stage != under->status.stage) {
        under->answered = false;
        under->licenceSince = now;
    }
    under->status = std::move(status);
}

} // namespace opensu::lan
