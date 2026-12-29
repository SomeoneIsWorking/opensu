#include "workshop_launch.hpp"

#include <utility>

namespace opensu::app {

bool WorkshopLaunch::begin(const library::Game& game, LaunchRequest request) {
    const std::optional<std::uint32_t> app =
        game.fromFumarole ? library::steamAppOf(game) : std::nullopt;
    if (held_ || !app) {
        return false;
    }
    const auto job = service_.jobs().get().find(*app);
    if (job == service_.jobs().get().end() || !job->second.active()) {
        return false;
    }
    held_ = Held{.game = game, .request = std::move(request), .app = *app};
    hooks_.show(game);
    hooks_.update("Downloading Workshop items…", std::nullopt);
    return true;
}

void WorkshopLaunch::service() {
    if (!held_) {
        return;
    }
    const WorkshopService::Job& job = service_.jobs().get().at(held_->app);
    if (job.active()) {
        if (job.progress && job.progress->total > 0) {
            hooks_.update("Downloading " + job.progress->title + "…",
                          static_cast<double>(job.progress->done) /
                              static_cast<double>(job.progress->total));
        }
        return;
    }
    if (job.ended && !job.ended->error.empty()) {
        hooks_.say("Workshop items not updated. " + job.ended->error);
    } else if (job.ended && !job.ended->failed.empty()) {
        hooks_.say("Workshop: " + job.ended->failed.front().title + " could not be updated");
    }
    Held held = std::move(*held_);
    held_.reset();
    hooks_.play(held.game, std::move(held.request));
}

} // namespace opensu::app
