#include "install_elsewhere.hpp"

#include <algorithm>
#include <iterator>
#include <memory>
#include <utility>

#include "gpu2d/ui/screen.hpp"

#include "lan/remote_library.hpp"
#include "library/titles.hpp"
#include "ui/message_text.hpp"

namespace opensu::app {
namespace {

using lan::wire::InstallStage;
using lan::wire::isOver;

constexpr double wholePercent = 100.0;

/// `listed` on `host` as a library game, to be grouped with this device's versions.
library::Game asGame(const InstallElsewhere::Host& host, const lan::wire::ListedGame& listed) {
    return lan::remoteVersions(lan::Peer{.id = host.id, .name = host.name}, listed, {}, {}, {},
                               true, std::nullopt)
        .front();
}

/// The version of `game` among `there`, a device's games not in the library; null without one.
const library::Game* versionAmong(const library::Game& game,
                                  const std::vector<library::Game>& versions,
                                  const std::vector<library::Game>& there) {
    std::vector<library::Game> all = versions;
    all.insert(all.end(), there.begin(), there.end());
    for (const library::Game& copy : library::copiesOf(all, game)) {
        const auto found = std::ranges::find(there, copy.id, &library::Game::id);
        if (found != there.end()) {
            return &*found;
        }
    }
    return nullptr;
}

DownloadState stateOf(InstallStage stage) {
    switch (stage) {
    case InstallStage::Asked:
    case InstallStage::Queued:
        return DownloadState::Queued;
    case InstallStage::Downloading:
        return DownloadState::Downloading;
    case InstallStage::Paused:
    case InstallStage::Licence:
        return DownloadState::Paused;
    case InstallStage::Installing:
        return DownloadState::Installing;
    case InstallStage::Finished:
        return DownloadState::Finished;
    case InstallStage::Failed:
        return DownloadState::Failed;
    case InstallStage::Cancelled:
        break;
    }
    return DownloadState::Cancelled;
}

CopyLook lookOf(const InstallElsewhere::Job& job) {
    const lan::wire::InstallStatus& status = job.status;
    CopyLook look{.kind = DownloadKind::LanInstall,
                  .id = elsewhereId(job.hostId, status.game),
                  .title = status.title,
                  .from = job.hostName,
                  .state = stateOf(status.stage)};
    if (job.away && !isOver(status.stage)) {
        look.detail = job.hostName + " can't be reached now. The install goes on there.";
        return look;
    }
    look.done = status.done;
    look.total = status.total;
    if (status.percent) {
        look.fraction = *status.percent / wholePercent;
    }
    look.bytesPerSecond = status.perSecond;
    look.secondsLeft = status.secondsLeft;
    look.detail = status.stage == InstallStage::Licence
                      ? "Waits for its licence agreement to be accepted"
                      : ui::sentence(status.note);
    return look;
}

} // namespace

std::string elsewhereId(const std::string& hostId, const std::string& gameId) {
    return hostId + ":" + gameId;
}

std::string installingText(const InstallElsewhere::Job& job) {
    const lan::wire::InstallStatus& status = job.status;
    std::string text = "Installing on " + job.hostName;
    if (status.stage == InstallStage::Licence) {
        return text + " · Licence agreement";
    }
    if (status.stage == InstallStage::Asked || status.stage == InstallStage::Queued) {
        return text + " · Queued";
    }
    return status.percent && !job.away ? text + " · " + std::to_string(*status.percent) + "%"
                                       : text;
}

const InstallElsewhere::Job* InstallElsewhere::jobOf(const std::string& hostId,
                                                     const std::string& gameId) const {
    const auto found = std::ranges::find_if(jobs_, [&](const Job& job) {
        return job.hostId == hostId && job.status.game == gameId;
    });
    return found == jobs_.end() ? nullptr : &*found;
}

const std::vector<library::Game>&
InstallElsewhere::shelfOf(const lan::RemoteInstalls::Offer& offer) {
    Shelf& shelf = shelves_[offer.host.id];
    if (shelf.from != offer.games) {
        shelf.from = offer.games;
        shelf.games.clear();
        if (offer.games != nullptr) {
            std::ranges::transform(*offer.games, std::back_inserter(shelf.games),
                                   [&offer](const lan::wire::ListedGame& listed) {
                                       return asGame(offer.host, listed);
                                   });
        }
    }
    return shelf.games;
}

std::vector<InstallElsewhere::There> InstallElsewhere::thereOf(const library::Game& game) {
    lan::RemoteInstalls* const remote = hooks_.remote();
    if (remote == nullptr) {
        return {};
    }
    const std::vector<library::Game> versions = hooks_.versions(game);
    std::vector<There> there;
    const std::vector<lan::RemoteInstalls::Offer> offers = remote->offers();
    for (const lan::RemoteInstalls::Offer& offer : offers) {
        if (std::ranges::find(versions, offer.host.id, &library::Game::hostId) != versions.end()) {
            continue;
        }
        const library::Game* const found = versionAmong(game, versions, shelfOf(offer));
        if (found == nullptr) {
            continue;
        }
        const Job* const job = jobOf(offer.host.id, found->sourceId);
        there.push_back(There{
            .target = Target{.host = offer.host, .gameId = found->sourceId, .title = found->title},
            .job = job != nullptr && !isOver(job->status.stage) ? job : nullptr});
    }
    // A device out of reach goes on with what it was asked.
    for (const Job& job : jobs_) {
        const Host host{.id = job.hostId, .name = job.hostName, .revision = {}};
        if (isOver(job.status.stage) || std::ranges::any_of(offers, [&](const auto& offer) {
                return offer.host.id == job.hostId;
            })) {
            continue;
        }
        const std::vector<library::Game> alone{
            asGame(host, lan::wire::ListedGame{.id = job.status.game, .title = job.status.title})};
        if (versionAmong(game, versions, alone) != nullptr) {
            there.push_back(There{
                .target =
                    Target{.host = host, .gameId = job.status.game, .title = job.status.title},
                .job = &job});
        }
    }
    std::ranges::sort(there, {}, [](const There& each) {
        return each.target.host.name;
    });
    return there;
}

std::vector<ui::ElsewhereInstall> InstallElsewhere::rowsFor(const library::Game& game) {
    std::vector<ui::ElsewhereInstall> rows;
    std::vector<const Host*> free;
    const std::vector<There> there = thereOf(game);
    for (const There& each : there) {
        if (each.job != nullptr) {
            rows.push_back(ui::ElsewhereInstall{.deviceId = each.target.host.id,
                                                .label = installingText(*each.job)});
        } else {
            free.push_back(&each.target.host);
        }
    }
    if (free.size() == 1) {
        rows.push_back(ui::ElsewhereInstall{.deviceId = free.front()->id,
                                            .label = "Install on " + free.front()->name});
    } else if (!free.empty()) {
        rows.push_back(ui::ElsewhereInstall{.deviceId = {}, .label = "Install on another device"});
    }
    return rows;
}

void InstallElsewhere::pick(const library::Game& game, const std::string& deviceId) {
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    for (const There& each : thereOf(game)) {
        const Target& target = each.target;
        if (!deviceId.empty() && target.host.id == deviceId) {
            if (each.job != nullptr) {
                show(target.host.id, target.gameId);
            } else {
                confirm(target.host, target.gameId, game.title);
            }
            return;
        }
        if (each.job == nullptr) {
            choices.push_back(
                gpu2d::ui::Dialog::Choice{.label = target.host.name,
                                          .chosen =
                                              [this, target = target, title = game.title] {
                                                  install(target.host, target.gameId, title);
                                              },
                                          .kind = gpu2d::ui::ButtonKind::Normal,
                                          .exits = false});
        }
    }
    if (!deviceId.empty() || choices.empty()) {
        // The device left, or has the game by now, since the row was drawn.
        hooks_.say("That device can't install " + game.title + " now.", true);
        hooks_.changed();
        return;
    }
    choices.push_back(gpu2d::ui::Dialog::Choice{
        .label = "Cancel", .chosen = {}, .kind = gpu2d::ui::ButtonKind::Normal, .exits = true});
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<gpu2d::ui::Dialog>(
        "Install " + game.title, "Choose the device to install it on.", std::move(choices)));
}

void InstallElsewhere::confirm(const Host& host, const std::string& gameId,
                               const std::string& title) {
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    choices.push_back(gpu2d::ui::Dialog::Choice{.label = "Install",
                                                .chosen =
                                                    [this, host = host, gameId, title] {
                                                        install(host, gameId, title);
                                                    },
                                                .kind = gpu2d::ui::ButtonKind::Primary,
                                                .exits = false});
    choices.push_back(gpu2d::ui::Dialog::Choice{
        .label = "Cancel", .chosen = {}, .kind = gpu2d::ui::ButtonKind::Normal, .exits = true});
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<gpu2d::ui::Dialog>(
        title, "Install it on " + host.name + "? It downloads there, not here.",
        std::move(choices)));
}

void InstallElsewhere::install(const Host& host, const std::string& gameId,
                               const std::string& title) {
    if (lan::RemoteInstalls* const remote = hooks_.remote()) {
        remote->install(host, gameId, title);
    }
}

void InstallElsewhere::show(const std::string& hostId, const std::string& gameId) {
    const Job* const job = jobOf(hostId, gameId);
    if (job != nullptr && job->status.stage == InstallStage::Licence && asking_.empty()) {
        // Asked by `service`, which has it wait while another question is up.
        answered_.clear();
        return;
    }
    hooks_.openDownloads(elsewhereKey(elsewhereId(hostId, gameId)));
}

std::optional<InstallElsewhere::Target> InstallElsewhere::named(const std::string& device,
                                                                const std::string& game,
                                                                std::string& why) const {
    const lan::RemoteInstalls* const remote = hooks_.remote();
    const std::vector<lan::RemoteInstalls::Offer> offers =
        remote != nullptr ? remote->offers() : std::vector<lan::RemoteInstalls::Offer>{};
    const auto offer = std::ranges::find_if(offers, [&device](const auto& each) {
        return each.host.id == device ||
               library::titleKey(each.host.name) == library::titleKey(device);
    });
    if (offer == offers.end()) {
        why = "no device " + device + " in reach lets this one install games there";
        return std::nullopt;
    }
    if (offer->games == nullptr) {
        why = offer->host.name + " has not listed its games yet";
        return std::nullopt;
    }
    const auto found = std::ranges::find_if(*offer->games, [&game](const auto& listed) {
        return listed.id == game || library::titleKey(listed.title) == library::titleKey(game);
    });
    if (found == offer->games->end()) {
        why = offer->host.name + " lists no game " + game + " it could install";
        return std::nullopt;
    }
    return Target{.host = offer->host, .gameId = found->id, .title = found->title};
}

std::vector<InstallElsewhere::Device> InstallElsewhere::devices() const {
    const lan::RemoteInstalls* const remote = hooks_.remote();
    std::vector<Device> devices;
    if (remote == nullptr) {
        return devices;
    }
    for (const lan::RemoteInstalls::Offer& offer : remote->offers()) {
        devices.push_back(Device{
            .host = offer.host,
            .games = offer.games != nullptr ? std::optional{offer.games->size()} : std::nullopt});
    }
    return devices;
}

std::vector<CopyLook> InstallElsewhere::downloads() const {
    std::vector<CopyLook> looks;
    std::ranges::transform(jobs_, std::back_inserter(looks), lookOf);
    return looks;
}

void InstallElsewhere::cancel(const std::string& id) {
    lan::RemoteInstalls* const remote = hooks_.remote();
    for (const Job& job : jobs_) {
        if (elsewhereId(job.hostId, job.status.game) != id) {
            continue;
        }
        if (job.away || remote == nullptr) {
            hooks_.say(job.hostName + " can't be reached now, so it can't be told to stop.", true);
        } else {
            remote->cancel(job.hostId, job.status.game);
        }
        return;
    }
}

void InstallElsewhere::tell(const Job& job) const {
    const std::string there = job.status.title + " on " + job.hostName;
    switch (job.status.stage) {
    case InstallStage::Finished:
        hooks_.say(job.status.title + " is installed on " + job.hostName + ".", false);
        break;
    case InstallStage::Failed:
        hooks_.say("Couldn't install " + there + ". " + ui::sentence(job.status.note), true);
        break;
    case InstallStage::Cancelled:
        hooks_.say("Stopped installing " + there + ".", false);
        break;
    case InstallStage::Asked:
    case InstallStage::Queued:
    case InstallStage::Downloading:
    case InstallStage::Paused:
    case InstallStage::Installing:
    case InstallStage::Licence:
        break;
    }
}

void InstallElsewhere::askLicence() {
    const auto waiting = [this](const std::string& id) {
        return std::ranges::any_of(jobs_, [&id](const Job& job) {
            return job.status.stage == InstallStage::Licence && !job.away &&
                   elsewhereId(job.hostId, job.status.game) == id;
        });
    };
    if (!answered_.empty() && !waiting(answered_)) {
        answered_.clear();
    }
    if (!asking_.empty()) {
        if (!waiting(asking_)) {
            question_.close();
            asking_.clear();
        } else if (!question_.isOpen()) {
            // Something else closed it unanswered: it asks again.
            asking_.clear();
        }
        return;
    }
    const auto waits = std::ranges::find_if(jobs_, [this](const Job& job) {
        return job.status.stage == InstallStage::Licence && !job.away &&
               elsewhereId(job.hostId, job.status.game) != answered_;
    });
    if (waits == jobs_.end() || hooks_.gameRunning()) {
        return;
    }
    asking_ = elsewhereId(waits->hostId, waits->status.game);
    question_.ask(waits->status.title + " on " + waits->hostName,
                  "Installing it means accepting its licence agreement.", "Accept",
                  [this, hostId = waits->hostId, gameId = waits->status.game](bool accepted) {
                      answered_ = std::exchange(asking_, {});
                      if (lan::RemoteInstalls* const remote = hooks_.remote()) {
                          remote->answer(hostId, gameId, accepted);
                      }
                  });
}

void InstallElsewhere::service() {
    lan::RemoteInstalls* const remote = hooks_.remote();
    if (remote == nullptr) {
        if (seen_ != 0) {
            seen_ = 0;
            jobs_.clear();
            shelves_.clear();
            hooks_.changed();
        }
    } else if (const std::uint64_t changes = remote->changes(); changes != seen_) {
        seen_ = changes;
        const std::vector<Job> before = std::exchange(jobs_, remote->jobs());
        for (const Job& job : jobs_) {
            const auto was = std::ranges::find_if(before, [&job](const Job& each) {
                return each.hostId == job.hostId && each.status.game == job.status.game;
            });
            if (isOver(job.status.stage) && (was == before.end() || !isOver(was->status.stage))) {
                tell(job);
            }
        }
        for (const std::string& problem : remote->takeProblems()) {
            hooks_.say(ui::sentence(problem), true);
        }
        hooks_.changed();
    }
    askLicence();
}

} // namespace opensu::app
