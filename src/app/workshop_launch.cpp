#include "workshop_launch.hpp"

#include <utility>

#include "library/fumarole_workshop.hpp"
#include "route_question.hpp"

namespace opensu::app {
namespace {

namespace workshop = library::fumarole::workshop;

constexpr const char* checkingLine = "Checking Workshop items…";

} // namespace

bool WorkshopLaunch::begin(const library::Game& game, LaunchRequest request) {
    const std::optional<std::uint32_t> app =
        game.fromFumarole ? library::steamAppOf(game) : std::nullopt;
    if (held_ || !app || !workshop::hasRecord(dataDir_, *app)) {
        return false;
    }
    const auto job = service_.jobs().get().find(*app);
    const bool known = job != service_.jobs().get().end();
    if (known && !job->second.running && job->second.endedAt && job->second.ended &&
        job->second.ended->error.empty() && !job->second.ended->stopped &&
        Clock::now() - *job->second.endedAt < freshFor) {
        return false;
    }
    held_ = Held{.game = game, .request = std::move(request), .app = *app, .number = ++begun_};
    hooks_.show(game);
    hooks_.update(checkingLine, std::nullopt);
    if (known && job->second.active()) {
        askOrBring();
        return true;
    }
    // The record is read without a sign-in, so a game with no items left costs none.
    service_.ask({"installed", std::to_string(*app)},
                 [this, number = held_->number](const WorkshopService::Answer& answer) {
                     if (held_ && held_->number == number) {
                         looked(answer);
                     }
                 });
    return true;
}

void WorkshopLaunch::looked(const WorkshopService::Answer& answer) {
    if (!held_) {
        return;
    }
    const auto* items = std::get_if<workshop::Items>(&answer);
    if (items == nullptr || items->items.empty()) {
        held_->done = true;
        return;
    }
    askOrBring();
}

void WorkshopLaunch::askOrBring() {
    held_->asking = !held_->game.routes.empty();
    if (!held_->asking) {
        bring();
    }
}

void WorkshopLaunch::bring() {
    held_->syncing = true;
    const auto job = service_.jobs().get().find(held_->app);
    if (job == service_.jobs().get().end() || !job->second.active()) {
        service_.sync(held_->app);
    }
}

void WorkshopLaunch::hearAnswer() {
    const std::optional<launch::SteamLaunchReply> reply =
        mailbox_.ask({.gameId = held_->game.id,
                      .title = held_->game.title,
                      .asked = routeQuestion(held_->game)});
    if (!reply) {
        return;
    }
    if (!reply->value) {
        cancel();
        return;
    }
    held_->asking = false;
    const bool mods = playsMods(held_->game, *reply->value);
    startAsAnswered(*reply->value, held_->game);
    if (mods) {
        bring();
    } else {
        held_->done = true;
    }
}

void WorkshopLaunch::cancel() {
    if (held_ && held_->asking) {
        mailbox_.withdrawQuestion(held_->game.id);
    }
    if (held_ && held_->syncing) {
        service_.stop();
    }
    held_.reset();
}

void WorkshopLaunch::service() {
    if (held_ && held_->asking) {
        hearAnswer();
    }
    if (!held_) {
        return;
    }
    if (held_->syncing) {
        const WorkshopService::Job& job = service_.jobs().get().at(held_->app);
        if (job.active()) {
            if (job.progress && job.progress->total > 0) {
                hooks_.update("Downloading " + job.progress->title + "…",
                              static_cast<double>(job.progress->done) /
                                  static_cast<double>(job.progress->total));
            }
            return;
        }
        held_->done = true;
        if (job.ended && !job.ended->error.empty()) {
            hooks_.say("Workshop items not updated. " + job.ended->error);
        } else if (job.ended && !job.ended->failed.empty()) {
            hooks_.say("Workshop: " + job.ended->failed.front().title + " could not be updated");
        }
    }
    if (held_->done) {
        Held held = std::move(*held_);
        held_.reset();
        hooks_.play(held.game, std::move(held.request));
    }
}

} // namespace opensu::app
