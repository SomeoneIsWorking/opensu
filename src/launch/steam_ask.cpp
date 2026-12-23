#include "steam_ask.hpp"

#include "lucent/log.h"

namespace opensu::launch {

SteamAsk::SteamAsk(SteamGate& steam, const library::Game& game, const Player& player)
    : steam_{steam}, game_{game}, player_{player} {
}

SteamAsk::Outcome SteamAsk::service(const SteamAppActivity& launch) {
    if (!steam_.ownsClient()) {
        return Outcome::GoesOn;
    }
    const std::string& request = launch.question ? launch.question->request : launch.notice;
    if (request.empty()) {
        standing_ = {};
        return Outcome::GoesOn;
    }
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    if (standing_ != std::pair{launch.actionId, request}) {
        lucent::info("launch", "Steam's launch of {} waits on {}", game_.title, request);
        standing_ = {launch.actionId, request};
        since_ = now;
        answered_ = false;
    }
    if (answered_ || now - since_ < settleTime) {
        return Outcome::GoesOn;
    }
    if (!launch.question) {
        answered_ = true;
        return steam_.answerLaunch(game_.sourceId, launch.actionId, request, request)
                   ? Outcome::GoesOn
                   : Outcome::Refused;
    }
    const std::optional<SteamLaunchReply> reply =
        player_ ? player_(*launch.question) : std::nullopt;
    if (!reply) {
        return Outcome::GoesOn;
    }
    answered_ = true;
    if (!reply->value) {
        lucent::info("launch", "{} was cancelled at {}", game_.title, request);
        return Outcome::Cancelled;
    }
    return steam_.answerLaunch(game_.sourceId, launch.actionId, request, *reply->value)
               ? Outcome::GoesOn
               : Outcome::Refused;
}

} // namespace opensu::launch
