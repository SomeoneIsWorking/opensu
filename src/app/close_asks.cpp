#include "close_asks.hpp"

#include <set>
#include <utility>

#include "lucent/log.h"

namespace opensu::app {

void CloseAsks::playing(std::map<std::string, std::string> open) {
    const std::lock_guard lock{mutex_};
    open_ = std::move(open);
}

lan::wire::PlayVerdict CloseAsks::ask(const lan::Peer& peer, const std::string& gameId) {
    const std::lock_guard lock{mutex_};
    const auto game = open_.find(gameId);
    if (game == open_.end()) {
        waiting_.erase(peer.id);
        return lan::wire::PlayVerdict{.verdict = "closed", .port = 0, .why = {}};
    }
    const auto waiting = waiting_.find(peer.id);
    if (waiting != waiting_.end() && waiting->second.gameId == gameId) {
        if (waiting->second.why.empty()) {
            return lan::wire::PlayVerdict{.verdict = "waiting", .port = 0, .why = {}};
        }
        std::string why = std::move(waiting->second.why);
        waiting_.erase(waiting);
        return lan::wire::PlayVerdict{.verdict = "declined", .port = 0, .why = std::move(why)};
    }
    waiting_.insert_or_assign(peer.id, Waiting{.gameId = gameId, .why = {}});
    lucent::info("remote", "{} closes {} here", peer.name, game->second);
    return lan::wire::PlayVerdict{.verdict = "waiting", .port = 0, .why = {}};
}

void CloseAsks::service() {
    std::unique_lock lock{mutex_};
    std::set<std::string> closing;
    for (auto& [peer, waiting] : waiting_) {
        if (std::exchange(waiting.due, false) && open_.contains(waiting.gameId)) {
            closing.insert(waiting.gameId);
        }
    }
    for (const std::string& id : closing) {
        const std::string title = open_.at(id);
        lock.unlock();
        const std::string refused = close_(id);
        lock.lock();
        if (refused.empty()) {
            lucent::info("remote", "closed {} for another " OPENSU_DISPLAY_NAME, title);
            continue;
        }
        lucent::warn("remote", "{} did not close for another " OPENSU_DISPLAY_NAME ": {}", title,
                     refused);
        for (auto& [peer, waiting] : waiting_) {
            if (waiting.gameId == id) {
                waiting.why = refused;
            }
        }
    }
}

} // namespace opensu::app
