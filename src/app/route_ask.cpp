#include "route_ask.hpp"

#include <cstddef>
#include <utility>

#include "library/launch_options.hpp"
#include "lucent/log.h"

namespace opensu::app {

bool RouteAsk::begin(library::Game& game, const LaunchRequest& request) {
    if (game.routes.empty()) {
        return false;
    }
    if (const library::StartRoute* kept = library::routeKept(settings_.layers(), game)) {
        lucent::info("launch", "{} starts by {}, as kept", game.title, kept->label);
        library::startBy(*kept, game);
        return false;
    }
    held_ = Held{.game = game, .request = request};
    return true;
}

launch::SteamLaunchQuestion RouteAsk::questionOf(const Held& held) {
    launch::SteamLaunchQuestion question{.request = "route",
                                         .text = "How should " + held.game.title + " start?"};
    for (std::size_t route = 0; route < held.game.routes.size(); ++route) {
        question.answers.push_back(
            {.label = held.game.routes[route].label, .value = std::to_string(route)});
    }
    question.answers.push_back(
        {.label = std::string{"Always use this option: "} + (held.always ? "Yes" : "No"),
         .value = always});
    return question;
}

void RouteAsk::cancel() {
    if (held_) {
        mailbox_.withdrawQuestion(held_->game.id);
        held_.reset();
    }
}

void RouteAsk::service() {
    if (!held_) {
        return;
    }
    const std::optional<launch::SteamLaunchReply> reply = mailbox_.ask(
        {.gameId = held_->game.id, .title = held_->game.title, .asked = questionOf(*held_)});
    if (!reply) {
        return;
    }
    if (!reply->value) {
        held_.reset();
        return;
    }
    if (*reply->value == always) {
        held_->always = !held_->always;
        return;
    }
    Held held = std::move(*held_);
    held_.reset();
    for (std::size_t route = 0; route < held.game.routes.size(); ++route) {
        if (*reply->value != std::to_string(route)) {
            continue;
        }
        const library::StartRoute picked = held.game.routes[route];
        lucent::info("launch", "{} starts by {}", held.game.title, picked.label);
        if (held.always) {
            library::keepRoute(settings_.layers(), held.game, &picked);
            settings_.save();
        }
        library::startBy(picked, held.game);
        play_(held.game, std::move(held.request));
        return;
    }
}

} // namespace opensu::app
