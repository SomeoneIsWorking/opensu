#include "workshop_service.hpp"

#include <algorithm>
#include <type_traits>
#include <utility>

#include "library/fumarole_installs.hpp"
#include "library/fumarole_lines.hpp"
#include "lucent/log.h"

namespace opensu::app {
namespace {

namespace workshop = library::fumarole::workshop;

/// The status fumarole exits with for a command it does not know.
constexpr int unknownCommandStatus = 2;

} // namespace

WorkshopService::WorkshopService(std::string program,
                                 std::function<std::string(std::uint32_t)> titleOf)
    : program_{std::move(program)}, titleOf_{std::move(titleOf)} {
}

void WorkshopService::ask(const std::vector<std::string>& words, Answered answered) {
    if (!session_) {
        session_ = std::make_unique<FumaroleSession>(
            program_, std::vector<std::string>{"workshop", "session"});
    }
    session_->say(library::fumarole::commandLine(words));
    waiting_.push_back(std::move(answered));
}

void WorkshopService::sync(std::uint32_t app) {
    change(app, [](Job& job) {
        job = Job{.running = true};
    });
    ask({"sync", std::to_string(app)}, [this, app](const Answer& answer) {
        if (const auto* error = std::get_if<workshop::Error>(&answer)) {
            change(app, [error, app](Job& job) {
                job.running = false;
                job.ended = workshop::Synced{.app = app, .error = error->message};
                job.endedAt = Clock::now();
            });
        }
    });
}

void WorkshopService::stop() {
    if (session_) {
        session_->say(library::fumarole::commandLine({"stop"}));
    }
    Jobs jobs = jobs_.get();
    for (auto& [app, job] : jobs) {
        job.stopping = job.running;
    }
    jobs_.set(std::move(jobs));
}

void WorkshopService::change(std::uint32_t app, const std::function<void(Job&)>& edit) {
    Jobs jobs = jobs_.get();
    edit(jobs[app]);
    jobs_.set(std::move(jobs));
}

void WorkshopService::answer(const Answer& answer) {
    if (waiting_.empty()) {
        lucent::warn("workshop", "an answer nobody asked for");
        return;
    }
    const Answered answered = std::move(waiting_.front());
    waiting_.pop_front();
    answered(answer);
}

void WorkshopService::hear(const std::string& line) {
    const std::optional<workshop::Event> event = workshop::parseEvent(line);
    if (!event) {
        lucent::warn("workshop", "fumarole said something unknown: {}", line.substr(0, 200));
        return;
    }
    std::visit(
        [this](const auto& said) {
            using Said = std::decay_t<decltype(said)>;
            if constexpr (std::is_same_v<Said, workshop::Progress>) {
                change(said.app, [&said](Job& job) {
                    job.running = true;
                    job.fetched = true;
                    job.progress = said;
                });
            } else if constexpr (std::is_same_v<Said, workshop::Synced>) {
                change(said.app, [&said](Job& job) {
                    job.running = said.again;
                    job.stopping = false;
                    job.fetched = job.fetched || !said.failed.empty();
                    job.ended = said;
                    job.endedAt = Clock::now();
                });
            } else {
                if constexpr (std::is_same_v<Said, workshop::Changed>) {
                    change(said.app, [](Job& job) {
                        job.fetched = job.running && job.fetched;
                        job.running = true;
                        job.stopping = false;
                    });
                }
                answer(said);
            }
        },
        *event);
}

std::string WorkshopService::whyEnded(int status) {
    switch (status) {
    case library::fumarole::signInsRefusedStatus:
        return library::fumarole::signInsRefusedWords;
    case library::fumarole::signInEndedStatus:
        return library::fumarole::signInEndedWords;
    case unknownCommandStatus:
        return "The fumarole here is too old for the Workshop. Update it.";
    default:
        return "The connection to Steam ended. Try again.";
    }
}

void WorkshopService::sessionEnded(int status) {
    lucent::info("workshop", "fumarole's session ended with status {}", status);
    session_.reset();
    const std::string why = whyEnded(status);
    Jobs jobs = jobs_.get();
    for (auto& [app, job] : jobs) {
        if (job.running) {
            job.running = false;
            job.stopping = false;
            job.ended = workshop::Synced{.app = app, .error = why};
            job.endedAt = Clock::now();
        }
    }
    jobs_.set(std::move(jobs));
    // An answer may ask again, which starts another session for the next `service`.
    for (const Answered& answered : std::exchange(waiting_, {})) {
        answered(workshop::Error{why});
    }
}

bool WorkshopService::busy() const {
    return kept_ || !waiting_.empty() || std::ranges::any_of(jobs_.get(), [](const auto& at) {
               return at.second.running;
           });
}

void WorkshopService::service() {
    std::erase_if(leaving_, [](const std::unique_ptr<FumaroleSession>& session) {
        static_cast<void>(session->heard());
        return session->ended().has_value();
    });
    if (!session_) {
        return;
    }
    for (const std::string& line : session_->heard()) {
        hear(line);
    }
    if (const std::optional<int> status = session_->ended()) {
        sessionEnded(*status);
    } else if (!busy()) {
        session_->leave();
        leaving_.push_back(std::move(session_));
    }
}

std::vector<CopyLook> WorkshopService::downloads() const {
    std::vector<CopyLook> looks;
    for (const auto& [app, job] : jobs_.get()) {
        if (!job.fetched || job.stopping || (!job.running && job.ended && job.ended->stopped)) {
            continue;
        }
        CopyLook look{.kind = DownloadKind::Workshop,
                      .id = std::to_string(app),
                      .title = titleOf_(app),
                      .state = DownloadState::Downloading};
        if (job.progress) {
            look.done = job.progress->done;
            look.total = job.progress->total;
            look.detail = job.progress->title;
            if (job.progress->bytesPerSecond > 0) {
                look.bytesPerSecond = job.progress->bytesPerSecond;
            }
        }
        if (!job.running && job.ended) {
            const workshop::Synced& ended = *job.ended;
            const bool failed = !ended.error.empty() || !ended.failed.empty();
            look.state = failed ? DownloadState::Failed : DownloadState::Finished;
            look.done = look.total;
            if (!ended.error.empty()) {
                look.detail = ended.error;
            } else if (!ended.failed.empty()) {
                look.detail = ended.failed.front().title + ": " + ended.failed.front().reason;
            }
        }
        looks.push_back(std::move(look));
    }
    return looks;
}

} // namespace opensu::app
