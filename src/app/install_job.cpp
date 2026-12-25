#include "install_job.hpp"

#include "lucent/log.h"

#include <utility>

namespace opensu::app {

void InstallJob::halt() {
    thread_.request_stop();
    if (thread_.joinable()) {
        thread_.join();
    }
}

void InstallJob::discard(const std::string& /*appId*/) {
}

bool InstallJob::prepare(const std::string& appId, std::string title) {
    const std::lock_guard lock{mutex_};
    if (running_) {
        return false;
    }
    running_ = true;
    over_ = false;
    stopping_ = Stopping::No;
    title_ = std::move(title);
    pending_.reset();
    decision_.reset();
    answer_.reset();
    status_ = Status{.serial = status_ ? status_->serial + 1 : 1,
                     .appId = appId,
                     .title = title_,
                     .phase = Phase::Running};
    return true;
}

bool InstallJob::start(std::string appId, std::string title) {
    if (!prepare(appId, std::move(title))) {
        return false;
    }
    thread_ = std::jthread{[this, appId = std::move(appId)](const std::stop_token& stop) {
        run(stop, appId);
        if (!stop.stop_requested()) {
            return;
        }
        Stopping why = Stopping::No;
        {
            const std::lock_guard lock{mutex_};
            // A job whose end came first is over; what it installed stays.
            why = over_ ? Stopping::No : stopping_;
        }
        if (why == Stopping::Pause) {
            post(Report{.line = "Paused", .finished = true, .paused = true});
            return;
        }
        // openSU closing stops a job too, and leaves what it downloaded for the next start.
        if (why == Stopping::Cancel) {
            discard(appId);
        }
        post(Report{.line = "Cancelled", .finished = true, .cancelled = true});
    }};
    return true;
}

bool InstallJob::startDiscard(std::string appId, std::string title) {
    if (!prepare(appId, std::move(title))) {
        return false;
    }
    thread_ = std::jthread{[this, appId = std::move(appId)] {
        discard(appId);
        post(Report{.line = "Cancelled", .finished = true, .cancelled = true});
    }};
    return true;
}

std::optional<InstallJob::Status> InstallJob::status() const {
    const std::lock_guard lock{mutex_};
    return status_;
}

void InstallJob::stopFor(Stopping why) {
    {
        const std::lock_guard lock{mutex_};
        if (!running_ || over_) {
            return;
        }
        stopping_ = why;
    }
    thread_.request_stop();
}

void InstallJob::cancel() {
    stopFor(Stopping::Cancel);
}

void InstallJob::pause() {
    stopFor(Stopping::Pause);
}

bool InstallJob::running() const {
    const std::lock_guard lock{mutex_};
    return running_;
}

std::string InstallJob::title() const {
    const std::lock_guard lock{mutex_};
    return title_;
}

std::optional<InstallJob::Report> InstallJob::take() {
    const std::lock_guard lock{mutex_};
    std::optional<Report> report = std::exchange(pending_, std::nullopt);
    if (report && report->finished) {
        running_ = false;
    }
    return report;
}

void InstallJob::decide(bool accepted) {
    {
        const std::lock_guard lock{mutex_};
        decision_ = accepted;
    }
    decided_.notify_all();
}

std::optional<bool> InstallJob::awaitDecision(const std::stop_token& stop) {
    std::unique_lock lock{mutex_};
    if (!decided_.wait(lock, stop, [this] {
            return decision_.has_value();
        })) {
        return std::nullopt;
    }
    return std::exchange(decision_, std::nullopt);
}

void InstallJob::answer(std::string text) {
    {
        const std::lock_guard lock{mutex_};
        if (!status_ || status_->phase != Phase::Question) {
            return;
        }
        status_->phase = Phase::Running;
        status_->question.reset();
        answer_ = std::move(text);
    }
    decided_.notify_all();
}

std::optional<std::string> InstallJob::awaitAnswer(const std::stop_token& stop) {
    std::unique_lock lock{mutex_};
    if (!decided_.wait(lock, stop, [this] {
            return answer_.has_value();
        })) {
        return std::nullopt;
    }
    return std::exchange(answer_, std::nullopt);
}

void InstallJob::post(Report report) {
    const std::lock_guard lock{mutex_};
    // The first finished report is the job's end; nothing after it counts.
    if (over_) {
        return;
    }
    over_ = report.finished;
    if (status_) {
        status_->line = report.line;
        if (report.fraction) {
            status_->fraction = report.fraction;
            status_->transfer = report.transfer;
            status_->from = report.from;
        }
        status_->failure = report.failure;
        status_->question = report.question;
        if (report.paused) {
            status_->phase = Phase::Paused;
        } else if (report.cancelled) {
            status_->phase = Phase::Cancelled;
        } else if (report.finished && !report.failure.empty()) {
            status_->phase = Phase::Failed;
            lucent::warn("install", "{} ({}) failed: {}", status_->title, status_->appId,
                         report.failure);
        } else if (report.finished) {
            status_->phase = Phase::Done;
        } else {
            status_->phase = report.licence    ? Phase::Licence
                             : report.question ? Phase::Question
                                               : Phase::Running;
        }
    }
    pending_ = std::move(report);
}

} // namespace opensu::app
