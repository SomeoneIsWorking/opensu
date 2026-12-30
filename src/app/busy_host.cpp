#include "busy_host.hpp"

#include <algorithm>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "library/shelf.hpp"

namespace opensu::app {

void BusyHost::ask(const library::Game& running, const library::Game& wanted,
                   const LaunchRequest& request) {
    const bool mine =
        std::ranges::find(running.playingAs, request.profile) != running.playingAs.end();
    const bool same = running.sourceId == wanted.sourceId;
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    const auto offer = [&choices](std::string label, std::function<void()> chosen) {
        choices.push_back(gpu2d::ui::Dialog::Choice{.label = std::move(label),
                                                    .chosen = std::move(chosen),
                                                    .kind = gpu2d::ui::ButtonKind::Normal,
                                                    .exits = false});
    };
    const auto playRunning = [this, &running, &request](RemoteSeat seat) {
        LaunchRequest asked = request;
        asked.seat = seat;
        return [this, running = running, asked = std::move(asked)] {
            hooks_.launch(running, asked);
        };
    };
    offer("Join", playRunning(RemoteSeat::Beside));
    // Another profile's seat that a guest holds is asked for there.
    offer("Continue here", playRunning(mine ? RemoteSeat::Own : RemoteSeat::TakeOver));
    if (!same) {
        offer("Close it and play " + wanted.title,
              [this, mine, running = running, wanted = wanted, request = request] {
                  if (mine) {
                      close(running, wanted, request);
                  } else {
                      confirmClose(running, wanted, request);
                  }
              });
    }
    choices.push_back(gpu2d::ui::Dialog::Choice{.label = "Cancel",
                                                .chosen =
                                                    [] {
                                                    },
                                                .kind = gpu2d::ui::ButtonKind::Normal,
                                                .exits = true});
    std::string text = mine ? "You're playing it there. " : "Another profile is playing it. ";
    text += "Join asks there for a seat of your own beside the others. Continue here moves the "
            "game to this device, and the one playing stops.";
    if (!same) {
        text += " If you close it, a game on a libretro core is saved first.";
    }
    navigator_.push(std::make_unique<gpu2d::ui::Dialog>(
        running.hostName + " is playing " + running.title, std::move(text), std::move(choices)));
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
    const bool listed = std::ranges::any_of(games, [&pending](const library::Game& game) {
        return game.hostId == pending.running.hostId && game.sourceId == pending.running.sourceId &&
               library::runsOnItsHost(game);
    });
    if (!listed) {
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
