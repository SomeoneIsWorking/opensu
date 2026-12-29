#include "downloads.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

#include "lucent/log.h"

namespace opensu::catalogue {
namespace {

/// Where the index is under a repository.
constexpr std::string_view indexPath = "/main/index.json";
constexpr std::chrono::hours checkEvery{24};
/// After a check that could not read the index, as at a start before the network is up.
constexpr std::chrono::minutes retryAfter{30};

} // namespace

std::size_t Downloads::Standing::updates() const {
    return static_cast<std::size_t>(std::ranges::count_if(offered, [this](const Entry& entry) {
        const auto found = here.find(entry.id);
        return found != here.end() && newerThan(entry, found->second);
    }));
}

Downloads::Downloads(Places places)
    : places_{std::move(places)},
      feed_{net::SignedFeed::Source{.name = std::string{places_.kind.content},
                                    .content = std::string{places_.kind.content},
                                    .address = places_.repository + std::string{indexPath},
                                    .file = places_.index},
            places_.key},
      installed_{places_.folder, places_.check} {
    // Before any of them is opened.
    installed_.settle();
    worker_ = std::jthread{[this](const std::stop_token& stop) {
        run(stop);
    }};
}

Downloads::~Downloads() {
    worker_.request_stop();
}

void Downloads::ask(Task task, const std::string& id, Doing doing) {
    {
        const std::lock_guard lock{mutex_};
        if (!standing_.work.try_emplace(id, Work{.doing = doing}).second) {
            return;
        }
        jobs_.push_back({.task = task, .id = id});
        ++generation_;
    }
    wake_.notify_all();
}

void Downloads::refresh() {
    {
        const std::lock_guard lock{mutex_};
        if (standing_.reading == Reading::UnderWay) {
            return;
        }
        standing_.reading = Reading::UnderWay;
        // The list first: what is downloading goes on from the one it was asked from.
        jobs_.push_front({.task = Task::Refresh, .id = {}});
        ++generation_;
    }
    wake_.notify_all();
}

void Downloads::get(const std::string& id) {
    ask(Task::Get, id, Doing::Waiting);
}

void Downloads::remove(const std::string& id) {
    ask(Task::Remove, id, Doing::Removing);
}

void Downloads::cancel(const std::string& id) {
    std::unique_lock lock{mutex_};
    if (getting_ == id) {
        std::stop_source download = cancelled_;
        lock.unlock();
        download.request_stop();
        return;
    }
    if (std::erase_if(jobs_, [&id](const Job& job) {
            return job.task == Task::Get && job.id == id;
        }) > 0) {
        standing_.work.erase(id);
        ++generation_;
    }
}

Downloads::Standing Downloads::standing() const {
    const std::lock_guard lock{mutex_};
    return standing_;
}

std::uint64_t Downloads::generation() const {
    const std::lock_guard lock{mutex_};
    return generation_;
}

std::vector<Downloads::Ended> Downloads::take() {
    const std::lock_guard lock{mutex_};
    return std::exchange(ended_, {});
}

std::optional<Entry> Downloads::find(std::string_view id) const {
    const std::lock_guard lock{mutex_};
    const auto found = std::ranges::find(standing_.offered, id, &Entry::id);
    return found == standing_.offered.end() ? std::nullopt : std::optional{*found};
}

void Downloads::look() {
    const std::optional<net::FeedText> index = feed_.kept();
    std::vector<Entry> offered =
        index ? entriesOf(index->text, places_.kind) : std::vector<Entry>{};
    std::map<std::string, InstalledFolders::Found, std::less<>> here;
    for (const Entry& each : offered) {
        here.emplace(each.id, installed_.find(each.id));
    }
    const std::lock_guard lock{mutex_};
    standing_.offered = std::move(offered);
    standing_.here = std::move(here);
    ++generation_;
}

void Downloads::lookAt(const std::string& id) {
    InstalledFolders::Found found = installed_.find(id);
    const std::lock_guard lock{mutex_};
    standing_.here.insert_or_assign(id, std::move(found));
    ++generation_;
}

void Downloads::readIndex(const std::stop_token& stop) {
    look();
    const std::optional<net::FeedText> kept = feed_.kept();
    const net::Result<bool> newer = feed_.fetch(stop, listings_, kept ? kept->revision : 0);
    if (newer.stopped()) {
        return;
    }
    Reading reading = Reading::Done;
    if (!newer) {
        lucent::warn("catalogue", "the {} to get: {}", places_.kind.content, newer.error());
        reading = net::isNotFound(newer.error()) ? Reading::Nothing : Reading::Failed;
    } else if (*newer) {
        look();
    }
    const std::lock_guard lock{mutex_};
    standing_.reading = reading;
    ++generation_;
}

void Downloads::end(Ended ended) {
    const std::lock_guard lock{mutex_};
    standing_.work.erase(ended.id);
    ended_.push_back(std::move(ended));
    ++generation_;
}

void Downloads::getEntry(const std::stop_token& stop, const std::string& id) {
    const std::optional<Entry> entry = find(id);
    if (!entry) {
        end({.id = id, .name = id, .outcome = Ended::Outcome::Failed, .why = "it is gone"});
        return;
    }
    std::stop_source cancelled;
    {
        const std::lock_guard lock{mutex_};
        getting_ = id;
        cancelled_ = cancelled;
        standing_.work[id] = {.doing = Doing::Getting};
        ++generation_;
    }
    const std::stop_callback atEnd{stop, [&cancelled] {
                                       cancelled.request_stop();
                                   }};
    const bool update = installed_.find(id).owner == InstalledFolders::Owner::Catalogue;
    const net::Result<bool> done =
        installed_.install(cancelled.get_token(), web_, places_.repository, *entry,
                           [this, &id](std::uint64_t received, std::uint64_t total) {
                               const int percent =
                                   total == 0 ? 0 : static_cast<int>(received * 100 / total);
                               const std::lock_guard lock{mutex_};
                               Work& work = standing_.work[id];
                               if (work.percent != percent) {
                                   work.percent = percent;
                                   ++generation_;
                               }
                               return true;
                           });
    {
        const std::lock_guard lock{mutex_};
        getting_.clear();
    }
    lookAt(id);
    if (done.stopped()) {
        const std::lock_guard lock{mutex_};
        standing_.work.erase(id);
        ++generation_;
        return;
    }
    Ended ended{.id = id,
                .name = entry->name,
                .outcome = update ? Ended::Outcome::Updated : Ended::Outcome::Installed};
    if (!done) {
        ended.outcome = Ended::Outcome::Failed;
        ended.why = done.error();
        lucent::warn("catalogue", "{} was not installed: {}", id, ended.why);
    }
    end(std::move(ended));
}

void Downloads::removeEntry(const std::string& id) {
    const std::optional<Entry> entry = find(id);
    Ended ended{.id = id, .name = entry ? entry->name : id, .outcome = Ended::Outcome::Removed};
    ended.why = installed_.remove(id);
    if (!ended.why.empty()) {
        ended.outcome = Ended::Outcome::Failed;
        lucent::warn("catalogue", "{} was not removed: {}", id, ended.why);
    }
    lookAt(id);
    end(std::move(ended));
}

void Downloads::run(const std::stop_token& stop) {
    using Clock = std::chrono::steady_clock;
    std::optional<Clock::time_point> checkAt;
    if (!installed_.fromCatalogue().empty()) {
        checkAt = Clock::now();
    }
    while (!stop.stop_requested()) {
        Job job;
        {
            std::unique_lock lock{mutex_};
            const auto asked = [this] {
                return !jobs_.empty();
            };
            // Nothing from the catalogue here, nothing to check.
            const bool woken =
                wake_.wait_until(lock, stop, checkAt.value_or(Clock::now() + checkEvery), asked);
            if (stop.stop_requested()) {
                return;
            }
            if (woken) {
                job = std::move(jobs_.front());
                jobs_.pop_front();
            } else if (!checkAt) {
                continue;
            }
        }
        switch (job.task) {
        case Task::Refresh:
            readIndex(stop);
            break;
        case Task::Get:
            getEntry(stop, job.id);
            break;
        case Task::Remove:
            removeEntry(job.id);
            break;
        }
        if (installed_.fromCatalogue().empty()) {
            checkAt.reset();
        } else if (job.task == Task::Refresh) {
            checkAt = Clock::now() + (standing().reading == Reading::Failed
                                          ? Clock::duration{retryAfter}
                                          : Clock::duration{checkEvery});
        } else if (!checkAt) {
            checkAt = Clock::now() + checkEvery;
        }
    }
}

} // namespace opensu::catalogue
