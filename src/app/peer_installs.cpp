#include "peer_installs.hpp"

#include <algorithm>
#include <utility>

#include "library/game_builds.hpp"
#include "ui/message_text.hpp"

namespace opensu::app {
namespace {

using lan::wire::InstallStage;
using lan::wire::InstallStatus;
using Phase = InstallJob::Phase;

InstallStage stageOf(DownloadState state) {
    switch (state) {
    case DownloadState::Downloading:
        return InstallStage::Downloading;
    case DownloadState::Paused:
        return InstallStage::Paused;
    case DownloadState::Installing:
        return InstallStage::Installing;
    case DownloadState::Queued:
    case DownloadState::Finished:
    case DownloadState::Failed:
    case DownloadState::Cancelled:
    case DownloadState::Uninstalling:
    case DownloadState::Uninstalled:
        break;
    }
    return InstallStage::Queued;
}

bool isOf(const Installs::Status& status, library::Source store, const std::string& id) {
    return status.work == Installs::Work::Install && status.store == store &&
           status.job.appId == id;
}

/// Puts how far `row` is in `status`.
void fill(InstallStatus& status, const DownloadRow* row) {
    if (row == nullptr || ended(row->state)) {
        return;
    }
    status.stage = stageOf(row->state);
    status.percent = percentOf(*row);
    status.done = row->bytesDone;
    status.total = row->bytesTotal;
    status.perSecond = row->bytesPerSecond;
    status.secondsLeft = row->secondsLeft;
}

bool over(Phase phase) {
    return phase == Phase::Done || phase == Phase::Failed || phase == Phase::Cancelled;
}

} // namespace

void PeerInstalls::service() {
    lan::InstallDesk* const desk = hooks_.desk();
    if (desk == nullptr) {
        jobs_.clear();
        return;
    }
    using Kind = lan::InstallDesk::Order::Kind;
    const auto now = lan::InstallDesk::Clock::now();
    for (const lan::InstallDesk::Order& order : desk->take(now)) {
        if (order.kind == Kind::Install) {
            start(*desk, order);
            continue;
        }
        const auto job = jobs_.find(order.game);
        if (job == jobs_.end()) {
            continue;
        }
        if (order.kind == Kind::Cancel) {
            downloads_.cancelInstall(job->second.store, job->second.sourceId);
        } else if (installs_.gameId() == order.game) {
            installs_.decide(order.kind == Kind::Accept);
        }
    }
    for (const std::string& id : desk->live()) {
        const auto job = jobs_.find(id);
        if (job == jobs_.end()) {
            continue;
        }
        InstallStatus status = standing(id, job->second);
        if (lan::wire::isOver(status.stage)) {
            jobs_.erase(job);
        }
        desk->report(std::move(status), now);
    }
}

std::string PeerInstalls::refusal(const library::Game& game) {
    if (game.installed) {
        return game.title + " is installed already.";
    }
    if (installs_.underWay(game)) {
        return game.title + " is being installed already.";
    }
    return installs_.start(game);
}

void PeerInstalls::start(lan::InstallDesk& desk, const lan::InstallDesk::Order& order) {
    const library::Game* const game = hooks_.game(order.game);
    std::optional<Installs::Status> before = installs_.status();
    const std::string refused =
        game != nullptr ? refusal(*game) : std::string{"That game isn't in this library any more."};
    if (!refused.empty()) {
        desk.report(InstallStatus{.game = order.game,
                                  .title = game != nullptr ? game->title : std::string{},
                                  .stage = InstallStage::Failed,
                                  .note = refused},
                    lan::InstallDesk::Clock::now());
        return;
    }
    if (before &&
        (!isOf(*before, game->source, library::buildSourceId(*game)) || !over(before->job.phase))) {
        before.reset();
    }
    jobs_[order.game] = Job{.store = game->source,
                            .sourceId = library::buildSourceId(*game),
                            .row = library::buildKey(*game),
                            .title = game->title,
                            .before = std::move(before)};
    hooks_.say(order.by + " is installing " + game->title + " here.", false);
}

InstallStatus PeerInstalls::standing(const std::string& id, const Job& job) const {
    InstallStatus status{.game = id, .title = job.title, .stage = InstallStage::Queued};
    if (std::ranges::any_of(installs_.waiting(), [&job](const Installs::Waiting& waiting) {
            return waiting.store == job.store && waiting.id == job.sourceId;
        })) {
        return status;
    }
    if (std::ranges::any_of(installs_.paused(), [&job](const Installs::Paused& paused) {
            return paused.job.store == job.store && paused.job.id == job.sourceId;
        })) {
        fill(status, downloads_.board().find(job.row));
        return status;
    }
    const std::optional<Installs::Status> install = installs_.status();
    const bool mine =
        install && isOf(*install, job.store, job.sourceId) &&
        !(over(install->job.phase) && job.before && job.before->job.serial == install->job.serial &&
          job.before->job.phase == install->job.phase);
    if (!mine) {
        // Taken off the queue here before its turn came.
        status.stage = InstallStage::Cancelled;
        return status;
    }
    switch (install->job.phase) {
    case Phase::Done:
        status.stage = InstallStage::Finished;
        return status;
    case Phase::Failed:
        status.stage = InstallStage::Failed;
        status.note = install->job.failure;
        return status;
    case Phase::Cancelled:
        status.stage = InstallStage::Cancelled;
        return status;
    case Phase::Licence:
        status.stage = InstallStage::Licence;
        return status;
    case Phase::Running:
    case Phase::Question:
    case Phase::Paused:
        break;
    }
    status.note = install->job.line;
    fill(status, downloads_.board().find(job.row));
    return status;
}

} // namespace opensu::app
