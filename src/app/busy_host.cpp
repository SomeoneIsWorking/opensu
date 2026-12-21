#include "busy_host.hpp"

#include <algorithm>
#include <utility>

#include "gpu2d/ui/screen.hpp"

#include "library/shelf.hpp"

namespace opensu::app {

void BusyHost::ask(const library::Game& running, const library::Game& wanted,
                   const LaunchRequest& request) {
    const bool mine =
        std::ranges::find(running.playingAs, request.profile) != running.playingAs.end();
    const bool controls = mine || running.hostControl;
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    LaunchRequest joining = request;
    joining.seat = RemoteSeat::Join;
    choices.push_back(
        gpu2d::ui::Dialog::Choice{.label = controls ? "Continue it here" : "Ask to join it",
                                  .chosen =
                                      [this, running = running, joining] {
                                          hooks_.launch(running, joining);
                                      },
                                  .kind = gpu2d::ui::ButtonKind::Normal,
                                  .exits = false});
    if (!controls) {
        LaunchRequest taking = request;
        taking.seat = RemoteSeat::TakeOver;
        choices.push_back(gpu2d::ui::Dialog::Choice{.label = "Ask to continue it here",
                                                    .chosen =
                                                        [this, running = running, taking] {
                                                            hooks_.launch(running, taking);
                                                        },
                                                    .kind = gpu2d::ui::ButtonKind::Normal,
                                                    .exits = false});
    }
    if (controls) {
        choices.push_back(gpu2d::ui::Dialog::Choice{
            .label = "Close it and play " + wanted.title,
            .chosen =
                [this, mine, running = running, wanted = wanted, request = request] {
                    if (mine) {
                        close(running, wanted, request);
                    } else {
                        confirmClose(running, wanted, request);
                    }
                },
            .kind = gpu2d::ui::ButtonKind::Normal,
            .exits = false});
    }
    choices.push_back(gpu2d::ui::Dialog::Choice{.label = "Cancel",
                                                .chosen =
                                                    [] {
                                                    },
                                                .kind = gpu2d::ui::ButtonKind::Normal,
                                                .exits = true});
    navigator_.push(std::make_unique<gpu2d::ui::Dialog>(
        running.hostName + " is playing " + running.title,
        mine ? "You're playing it there. Continue it here and it picks up where it is. If you "
               "close it, a game on a libretro core is saved first."
        : controls
            ? "Another profile is playing it. Continue it here and it picks up where it is. If you "
              "close it, a game on a libretro core is saved first."
            : "Another profile is playing it. Ask to join it or to continue it here, and its "
              "player there is asked.",
        std::move(choices)));
}

void BusyHost::confirmClose(const library::Game& running, const library::Game& wanted,
                            const LaunchRequest& request) {
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    choices.push_back(gpu2d::ui::Dialog::Choice{.label = "Cancel",
                                                .chosen =
                                                    [] {
                                                    },
                                                .kind = gpu2d::ui::ButtonKind::Normal,
                                                .exits = true});
    choices.push_back(gpu2d::ui::Dialog::Choice{
        .label = "Close it",
        .chosen =
            [this, running = running, wanted = wanted, request = request] {
                close(running, wanted, request);
            },
        .kind = gpu2d::ui::ButtonKind::Normal,
        .exits = false});
    navigator_.push(std::make_unique<gpu2d::ui::Dialog>(
        "Close " + running.title + "?",
        "Another profile is playing it on " + running.hostName + ".", std::move(choices)));
}

void BusyHost::closeThere(const library::Game& running, const std::string& profile) {
    close(running, std::nullopt, LaunchRequest{.profile = profile});
}

void BusyHost::close(const library::Game& running, std::optional<library::Game> wanted,
                     const LaunchRequest& request) {
    if (pending_) {
        hooks_.say("Still closing " + pending_->running.title, true);
        return;
    }
    auto heard = std::make_shared<Heard>();
    const bool asked = lan_.askPeers(
        [heard, host = running.hostId, game = running.sourceId,
         profile = request.profile](const lan::LanNode& node, const std::stop_token& stop) {
            std::string error;
            const bool closed = node.askToClose(stop, host, game, profile, error);
            if (stop.stop_requested()) {
                return;
            }
            const std::lock_guard lock{heard->mutex};
            heard->closed = closed;
            if (!closed) {
                heard->refusal = error.empty() ? std::string{"it did not close"} : error;
            }
        });
    if (!asked) {
        hooks_.say("Cannot reach " + running.hostName + " now", true);
        return;
    }
    hooks_.say("Closing " + running.title + " on " + running.hostName, false);
    pending_ = Pending{.running = running,
                       .wanted = std::move(wanted),
                       .request = request,
                       .heard = std::move(heard),
                       .closedAt = std::nullopt};
}

void BusyHost::service(const std::vector<library::Game>& games) {
    if (!pending_) {
        return;
    }
    Pending& pending = *pending_;
    const std::string& host = pending.running.hostName;
    if (!pending.closedAt) {
        const std::lock_guard lock{pending.heard->mutex};
        if (pending.heard->refusal) {
            hooks_.say(host + " did not close " + pending.running.title + ": " +
                           *pending.heard->refusal,
                       true);
            pending_.reset();
            return;
        }
        if (!pending.heard->closed) {
            return;
        }
        pending.closedAt = Clock::now();
        hooks_.say(host + " closed " + pending.running.title, false);
    }
    if (library::playingOn(games, pending.running.hostId) == nullptr) {
        Pending done = std::move(pending);
        pending_.reset();
        if (done.wanted) {
            hooks_.launch(*done.wanted, done.request);
        }
        return;
    }
    if (Clock::now() - *pending.closedAt > listingPatience) {
        hooks_.say(host + " still lists " + pending.running.title + " as playing", true);
        pending_.reset();
    }
}

} // namespace opensu::app
