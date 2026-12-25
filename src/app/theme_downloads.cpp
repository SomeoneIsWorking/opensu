#include "theme_downloads.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

#include "lucent/log.h"

namespace opensu::app {
namespace {

using theme::CatalogueTheme;
using theme::InstalledThemes;

constexpr std::chrono::hours checkEvery{24};
/// After a check that could not read the index, as at a start before the network is up.
constexpr std::chrono::minutes retryAfter{30};

} // namespace

std::size_t ThemeDownloads::Standing::updates() const {
    return static_cast<std::size_t>(std::ranges::count_if(themes, [this](const auto& theme) {
        const auto found = here.find(theme.id);
        return found != here.end() && theme::newerThan(theme, found->second);
    }));
}

ThemeDownloads::ThemeDownloads(Places places)
    : places_{std::move(places)},
      feed_{net::SignedFeed::Source{.name = "themes",
                                    .content = "themes",
                                    .address = places_.repository + std::string{theme::themesIndex},
                                    .file = places_.index},
            places_.key},
      installed_{places_.themes} {
    // Before the theme in force is opened.
    installed_.settle();
    worker_ = std::jthread{[this](const std::stop_token& stop) {
        run(stop);
    }};
}

ThemeDownloads::~ThemeDownloads() {
    worker_.request_stop();
}

void ThemeDownloads::ask(Task task, const std::string& id, Doing doing) {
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

void ThemeDownloads::refresh() {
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

void ThemeDownloads::get(const std::string& id) {
    ask(Task::Get, id, Doing::Waiting);
}

void ThemeDownloads::remove(const std::string& id) {
    ask(Task::Remove, id, Doing::Removing);
}

void ThemeDownloads::cancel(const std::string& id) {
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

ThemeDownloads::Standing ThemeDownloads::standing() const {
    const std::lock_guard lock{mutex_};
    return standing_;
}

std::uint64_t ThemeDownloads::generation() const {
    const std::lock_guard lock{mutex_};
    return generation_;
}

std::vector<ThemeDownloads::Ended> ThemeDownloads::take() {
    const std::lock_guard lock{mutex_};
    return std::exchange(ended_, {});
}

std::optional<CatalogueTheme> ThemeDownloads::find(std::string_view id) const {
    const std::lock_guard lock{mutex_};
    const auto found = std::ranges::find(standing_.themes, id, &CatalogueTheme::id);
    return found == standing_.themes.end() ? std::nullopt : std::optional{*found};
}

void ThemeDownloads::look() {
    const std::optional<net::FeedText> index = feed_.kept();
    std::vector<CatalogueTheme> themes =
        index ? theme::catalogueOf(index->text) : std::vector<CatalogueTheme>{};
    std::map<std::string, InstalledThemes::Found, std::less<>> here;
    for (const CatalogueTheme& each : themes) {
        here.emplace(each.id, installed_.find(each.id));
    }
    const std::lock_guard lock{mutex_};
    standing_.themes = std::move(themes);
    standing_.here = std::move(here);
    ++generation_;
}

void ThemeDownloads::lookAt(const std::string& id) {
    InstalledThemes::Found found = installed_.find(id);
    const std::lock_guard lock{mutex_};
    standing_.here.insert_or_assign(id, std::move(found));
    ++generation_;
}

void ThemeDownloads::readIndex(const std::stop_token& stop) {
    look();
    const std::optional<net::FeedText> kept = feed_.kept();
    const net::Result<bool> newer = feed_.fetch(stop, listings_, kept ? kept->revision : 0);
    if (newer.stopped()) {
        return;
    }
    Reading reading = Reading::Done;
    if (!newer) {
        lucent::warn("theme", "the themes to get: {}", newer.error());
        reading = net::isNotFound(newer.error()) ? Reading::Nothing : Reading::Failed;
    } else if (*newer) {
        look();
    }
    const std::lock_guard lock{mutex_};
    standing_.reading = reading;
    ++generation_;
}

void ThemeDownloads::end(Ended ended) {
    const std::lock_guard lock{mutex_};
    standing_.work.erase(ended.id);
    ended_.push_back(std::move(ended));
    ++generation_;
}

void ThemeDownloads::getTheme(const std::stop_token& stop, const std::string& id) {
    const std::optional<CatalogueTheme> theme = find(id);
    if (!theme) {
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
    const bool update = installed_.find(id).owner == InstalledThemes::Owner::Catalogue;
    const net::Result<bool> done =
        installed_.install(cancelled.get_token(), web_, places_.repository, *theme,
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
                .name = theme->name,
                .outcome = update ? Ended::Outcome::Updated : Ended::Outcome::Installed};
    if (!done) {
        ended.outcome = Ended::Outcome::Failed;
        ended.why = done.error();
        lucent::warn("theme", "{} was not installed: {}", id, ended.why);
    }
    end(std::move(ended));
}

void ThemeDownloads::removeTheme(const std::string& id) {
    const std::optional<CatalogueTheme> theme = find(id);
    Ended ended{.id = id, .name = theme ? theme->name : id, .outcome = Ended::Outcome::Removed};
    ended.why = installed_.remove(id);
    if (!ended.why.empty()) {
        ended.outcome = Ended::Outcome::Failed;
        lucent::warn("theme", "{} was not removed: {}", id, ended.why);
    }
    lookAt(id);
    end(std::move(ended));
}

void ThemeDownloads::run(const std::stop_token& stop) {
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
            getTheme(stop, job.id);
            break;
        case Task::Remove:
            removeTheme(job.id);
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

} // namespace opensu::app
