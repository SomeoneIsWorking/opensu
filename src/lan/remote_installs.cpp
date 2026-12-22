#include "remote_installs.hpp"

#include <algorithm>
#include <system_error>
#include <utility>

#include "lucent/log.h"

namespace opensu::lan {
namespace {

namespace fs = std::filesystem;

/// How often a host is asked how the installs under way there stand.
constexpr std::chrono::seconds pollEvery{1};
/// The covers a list scrolled past quickly leaves waiting: about two screens of them.
constexpr std::size_t mostCoversWanted = 60;

} // namespace

RemoteInstalls::RemoteInstalls(Setup setup)
    : setup_{std::move(setup)}, worker_{[this](const std::stop_token& stop) {
          run(stop);
      }} {
}

RemoteInstalls::~RemoteInstalls() {
    worker_.request_stop();
    wake_.notify_all();
}

const RemoteInstalls::Host* RemoteInstalls::hostIn(const std::string& hostId) const {
    const auto found = std::ranges::find(hosts_, hostId, &Host::id);
    return found == hosts_.end() ? nullptr : &*found;
}

RemoteInstalls::Job* RemoteInstalls::jobOf(const std::string& hostId, std::string_view game) {
    const auto found = std::ranges::find_if(jobs_, [&](const Job& job) {
        return job.hostId == hostId && job.status.game == game;
    });
    return found == jobs_.end() ? nullptr : &*found;
}

void RemoteInstalls::reach(std::vector<Host> hosts) {
    {
        const std::lock_guard lock{mutex_};
        hosts_ = std::move(hosts);
        // A list that could not be read is asked for again.
        std::erase_if(shelves_, [](const auto& shelf) {
            return !shelf.second.problem.empty();
        });
        for (const Host& host : hosts_) {
            pollDue_.insert(host.id);
        }
        for (Job& job : jobs_) {
            job.away = hostIn(job.hostId) == nullptr;
        }
    }
    changed();
    wake_.notify_all();
}

std::vector<RemoteInstalls::Offer> RemoteInstalls::offers() const {
    const std::lock_guard lock{mutex_};
    std::vector<Offer> offers;
    for (const Host& host : hosts_) {
        Offer offer{.host = host, .games = nullptr, .problem = {}};
        if (const auto shelf = shelves_.find(host.id); shelf != shelves_.end()) {
            offer.games = shelf->second.games;
            offer.problem = shelf->second.problem;
        }
        offers.push_back(std::move(offer));
    }
    return offers;
}

std::vector<RemoteInstalls::Job> RemoteInstalls::jobs() const {
    const std::lock_guard lock{mutex_};
    return jobs_;
}

void RemoteInstalls::post(Command command) {
    {
        const std::lock_guard lock{mutex_};
        commands_.push_back(std::move(command));
    }
    changed();
    wake_.notify_all();
}

void RemoteInstalls::install(const Host& host, const std::string& game, const std::string& title) {
    {
        const std::lock_guard lock{mutex_};
        Job job{.hostId = host.id,
                .hostName = host.name,
                .status = wire::InstallStatus{.game = game, .title = title}};
        if (Job* const known = jobOf(host.id, game)) {
            if (!wire::isOver(known->status.stage)) {
                return;
            }
            *known = std::move(job);
        } else {
            jobs_.push_back(std::move(job));
        }
        // The end the host is told of next would be this install's.
        seen_[host.id].erase(game);
        commands_.push_back(Command{.route = wire::installRoute,
                                    .hostId = host.id,
                                    .game = game,
                                    .body = wire::write(wire::GameRef{game})});
    }
    changed();
    wake_.notify_all();
}

void RemoteInstalls::cancel(const std::string& hostId, const std::string& game) {
    post(Command{.route = wire::installCancelRoute,
                 .hostId = hostId,
                 .game = game,
                 .body = wire::write(wire::GameRef{game})});
}

void RemoteInstalls::answer(const std::string& hostId, const std::string& game, bool accept) {
    post(Command{.route = wire::installLicenceRoute,
                 .hostId = hostId,
                 .game = game,
                 .body = wire::write(wire::LicenceAnswer{game, accept})});
}

std::vector<std::string> RemoteInstalls::takeProblems() {
    const std::lock_guard lock{mutex_};
    return std::exchange(problems_, {});
}

void RemoteInstalls::wantCover(const std::string& hostId, const std::string& token) {
    if (token.empty()) {
        return;
    }
    {
        const std::lock_guard lock{mutex_};
        const CoverKey key{hostId, token};
        if (covers_.contains(key)) {
            return;
        }
        std::erase(coversWanted_, key);
        coversWanted_.push_back(key);
        if (coversWanted_.size() > mostCoversWanted) {
            coversWanted_.erase(coversWanted_.begin());
        }
    }
    wake_.notify_all();
}

std::optional<fs::path> RemoteInstalls::cover(const std::string& hostId,
                                              const std::string& token) const {
    const std::lock_guard lock{mutex_};
    const auto found = covers_.find(CoverKey{hostId, token});
    return found == covers_.end() ? std::nullopt : std::optional{found->second};
}

fs::path RemoteInstalls::folderOf(const std::string& hostId) const {
    return setup_.covers / hostId / "installable";
}

std::set<std::string> RemoteInstalls::watched() const {
    std::set<std::string> watched;
    for (const Job& job : jobs_) {
        if (!wire::isOver(job.status.stage) && hostIn(job.hostId) != nullptr) {
            watched.insert(job.hostId);
        }
    }
    for (const auto& [hostId, games] : seen_) {
        if (!games.empty() && hostIn(hostId) != nullptr) {
            watched.insert(hostId);
        }
    }
    return watched;
}

void RemoteInstalls::run(const std::stop_token& stop) {
    while (!stop.stop_requested()) {
        std::deque<Command> commands;
        std::set<std::string> polls;
        std::vector<Host> lists;
        std::optional<CoverKey> cover;
        {
            std::unique_lock lock{mutex_};
            const auto stale = [this](const Host& host) {
                const auto shelf = shelves_.find(host.id);
                return shelf == shelves_.end() || shelf->second.revision != host.revision;
            };
            const auto due = [&] {
                return !commands_.empty() || !pollDue_.empty() || !coversWanted_.empty() ||
                       std::ranges::any_of(hosts_, stale);
            };
            if (watched().empty()) {
                wake_.wait(lock, stop, due);
            } else {
                wake_.wait_until(lock, stop, nextPoll_, due);
            }
            commands = std::exchange(commands_, {});
            polls = std::exchange(pollDue_, {});
            if (Clock::now() >= nextPoll_) {
                polls.merge(watched());
                nextPoll_ = Clock::now() + pollEvery;
            }
            std::ranges::copy_if(hosts_, std::back_inserter(lists), stale);
            if (!coversWanted_.empty()) {
                cover = std::move(coversWanted_.back());
                coversWanted_.pop_back();
            }
        }
        for (const Command& command : commands) {
            perform(command, stop);
            polls.insert(command.hostId);
        }
        for (const std::string& hostId : polls) {
            poll(hostId, stop);
        }
        for (const Host& host : lists) {
            list(host, stop);
        }
        if (cover) {
            fetchCover(*cover, stop);
        }
    }
}

void RemoteInstalls::perform(const Command& command, const std::stop_token& stop) {
    std::string error;
    if (setup_.ask(stop, command.hostId, "POST", command.route, command.body, error) ||
        stop.stop_requested()) {
        return;
    }
    lucent::info("lan", "{} {} on {} was refused: {}", command.route, command.game, command.hostId,
                 error);
    {
        const std::lock_guard lock{mutex_};
        Job* const job = jobOf(command.hostId, command.game);
        if (command.route == wire::installRoute && job != nullptr) {
            job->status.stage = wire::InstallStage::Failed;
            job->status.note = error;
        } else {
            problems_.push_back(std::move(error));
        }
    }
    changed();
}

void RemoteInstalls::poll(const std::string& hostId, const std::stop_token& stop) {
    wire::InstallsSeen seen;
    {
        const std::lock_guard lock{mutex_};
        const std::set<std::string>& games = seen_[hostId];
        seen.games.assign(games.begin(), games.end());
    }
    std::string error;
    const std::optional<std::string> body =
        setup_.ask(stop, hostId, "POST", wire::installStatusRoute, wire::write(seen), error);
    if (stop.stop_requested()) {
        return;
    }
    const std::optional<std::vector<wire::InstallStatus>> standing =
        body ? wire::readInstalls(*body) : std::nullopt;
    const std::lock_guard lock{mutex_};
    if (!standing) {
        for (Job& job : jobs_) {
            job.away = job.away || job.hostId == hostId;
        }
        changed();
        return;
    }
    for (const std::string& game : seen.games) {
        seen_[hostId].erase(game);
    }
    if (const Host* const host = hostIn(hostId)) {
        merge(*host, *standing);
    }
}

void RemoteInstalls::merge(const Host& host, const std::vector<wire::InstallStatus>& standing) {
    const std::vector<Job> before = jobs_;
    const auto asking = [&](const std::string& game) {
        return std::ranges::any_of(commands_, [&](const Command& command) {
            return command.hostId == host.id && command.game == game;
        });
    };
    for (const wire::InstallStatus& status : standing) {
        if (wire::isOver(status.stage) && asking(status.game)) {
            // How it ended before it was asked for again.
            continue;
        }
        Job* job = jobOf(host.id, status.game);
        if (job == nullptr) {
            jobs_.push_back(Job{.hostId = host.id, .hostName = host.name, .status = status});
            job = &jobs_.back();
        }
        std::string known = std::move(job->status.title);
        job->status = status;
        if (status.title.empty()) {
            job->status.title = std::move(known);
        }
        if (wire::isOver(status.stage)) {
            seen_[host.id].insert(status.game);
        }
        if (status.stage == wire::InstallStage::Finished) {
            unlist(host.id, status.game);
        }
    }
    for (Job& job : jobs_) {
        if (job.hostId != host.id) {
            continue;
        }
        job.away = false;
        if (!wire::isOver(job.status.stage) && !asking(job.status.game) &&
            std::ranges::find(standing, job.status.game, &wire::InstallStatus::game) ==
                standing.end()) {
            job.status.stage = wire::InstallStage::Failed;
            job.status.note =
                OPENSU_DISPLAY_NAME " on " + host.name + " was restarted before it was done";
        }
    }
    if (jobs_ != before) {
        changed();
    }
}

void RemoteInstalls::unlist(const std::string& hostId, const std::string& game) {
    const auto shelf = shelves_.find(hostId);
    if (shelf == shelves_.end() || shelf->second.games == nullptr ||
        std::ranges::find(*shelf->second.games, game, &wire::ListedGame::id) ==
            shelf->second.games->end()) {
        return;
    }
    std::vector<wire::ListedGame> left = *shelf->second.games;
    std::erase_if(left, [&game](const wire::ListedGame& listed) {
        return listed.id == game;
    });
    shelf->second.games = std::make_shared<const std::vector<wire::ListedGame>>(std::move(left));
    changed();
}

void RemoteInstalls::list(const Host& host, const std::stop_token& stop) {
    std::string error;
    const std::optional<std::string> body =
        setup_.ask(stop, host.id, "GET", wire::installListRoute, {}, error);
    if (stop.stop_requested()) {
        return;
    }
    std::optional<wire::Listing> listing = body ? wire::readListing(*body) : std::nullopt;
    if (body && !listing) {
        error = "its answer is not a list of games";
    }
    Shelf shelf{.revision = host.revision, .games = nullptr, .problem = error};
    if (listing) {
        lucent::info("lan", "{} could install {} games", host.name, listing->games.size());
        pruneCovers(host.id, listing->games);
        shelf.games =
            std::make_shared<const std::vector<wire::ListedGame>>(std::move(listing->games));
    } else {
        lucent::warn("lan", "the games {} could install cannot be listed: {}", host.name, error);
    }
    {
        const std::lock_guard lock{mutex_};
        shelves_[host.id] = std::move(shelf);
    }
    changed();
}

void RemoteInstalls::fetchCover(const CoverKey& wanted, const std::stop_token& stop) {
    fs::path file = setup_.cover(stop, wanted.first, wanted.second, folderOf(wanted.first));
    if (stop.stop_requested()) {
        return;
    }
    {
        const std::lock_guard lock{mutex_};
        covers_[wanted] = std::move(file);
    }
    changed();
}

void RemoteInstalls::pruneCovers(const std::string& hostId,
                                 const std::vector<wire::ListedGame>& games) const {
    std::set<std::string> tokens;
    for (const wire::ListedGame& game : games) {
        tokens.insert(game.cover);
    }
    std::error_code ec;
    std::vector<fs::path> gone;
    for (const fs::directory_entry& kept : fs::directory_iterator{folderOf(hostId), ec}) {
        if (!tokens.contains(kept.path().stem().string())) {
            gone.push_back(kept.path());
        }
    }
    for (const fs::path& file : gone) {
        fs::remove(file, ec);
    }
}

} // namespace opensu::lan
