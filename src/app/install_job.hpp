// install_job — one store job on a game, off the main loop: the thread, the latest report the loop
// takes, the state anyone may read, the licence answer a store may wait for, and the player's
// pause and cancel. A store's installer, the uninstaller and a plugin's sign-in are subclasses that
// supply run().
#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>

#include "library/transfer.hpp"
#include "plugin/program/messages.hpp"

namespace opensu::app {

class InstallJob {
  public:
    /// What the job has to tell the loop since it last asked.
    struct Report {
        /// The line for the panel ("Installing · 42%").
        std::string line;
        /// 0 to 1 once the download is measured.
        std::optional<double> fraction;
        /// The bytes of it, as far as the store says.
        library::Transfer transfer{};
        /// The paired openSU the files come from; empty for the store.
        std::string from{};
        /// A licence agreement waits on the player; answer with decide().
        bool licence{false};
        /// What the job asks the player; answer with answer().
        std::optional<plugin::program::Question> question{};
        /// The job is over: done, or `failure` says why not, or the player cancelled it.
        bool finished{false};
        std::string failure;
        bool cancelled{false};
        /// Over for now: the player paused it, and the next start goes on from what is on disk.
        bool paused{false};
    };

    /// `Done` is the job's success: the game installed, or uninstalled.
    enum class Phase : std::uint8_t { Running, Licence, Question, Done, Failed, Cancelled, Paused };

    /// Where the job stands, kept after it ends until the next start.
    struct Status {
        /// Counts starts, so each job is told apart.
        std::uint64_t serial{0};
        std::string appId{};
        std::string title{};
        Phase phase{Phase::Running};
        /// The latest report's line and measure.
        std::string line{};
        std::optional<double> fraction{};
        library::Transfer transfer{};
        std::string from{};
        std::string failure{};
        /// While the phase is Question.
        std::optional<plugin::program::Question> question{};
    };

    InstallJob(const InstallJob&) = delete;
    InstallJob& operator=(const InstallJob&) = delete;

    /// Starts the job on the store's `appId`, called `title`. False while it runs.
    bool start(std::string appId, std::string title);
    /// Deletes what a paused install of `appId` downloaded, as a cancel of a running one does,
    /// and ends cancelled. False while the job runs.
    bool startDiscard(std::string appId, std::string title);

    /// True from start() until the job's last report has been taken.
    [[nodiscard]] bool running() const;
    [[nodiscard]] std::string title() const;

    /// The latest report, once; nothing when there is no news.
    [[nodiscard]] std::optional<Report> take();

    /// The job's state now, without taking a report; nothing before the first start.
    [[nodiscard]] std::optional<Status> status() const;

    /// Stops the running job and deletes what its install downloaded; it ends with a cancelled
    /// report. Nothing while idle.
    void cancel();
    /// Stops the running job, keeping what is on disk; it ends with a paused report. Nothing while
    /// idle.
    void pause();

    /// The player's answer to the licence agreement a report asked about.
    void decide(bool accepted);
    /// The player's answer to the question a report asked: a choice's id or a file's path.
    void answer(std::string text);

  protected:
    InstallJob() = default;
    ~InstallJob() = default;

    /// Stops and joins the thread. A subclass calls this first in its destructor, so the thread
    /// is gone before the subclass's members are.
    void halt();

    /// The job, on its thread; it ends by posting a finished report unless `stop` was requested.
    virtual void run(const std::stop_token& stop, const std::string& appId) = 0;

    /// Deletes what a first install of `appId` left on disk, on the job's thread once it is
    /// stopped; nothing for a job that leaves an installed game.
    virtual void discard(const std::string& appId);

    void post(Report report);
    /// Waits for decide(); nothing when the job is stopped first.
    std::optional<bool> awaitDecision(const std::stop_token& stop);
    /// Waits for answer(); nothing when the job is stopped first.
    std::optional<std::string> awaitAnswer(const std::stop_token& stop);

  private:
    enum class Stopping : std::uint8_t { No, Cancel, Pause };

    /// Sets the state up for a new job; false while one runs.
    bool prepare(const std::string& appId, std::string title);
    /// Asks the thread to stop, for `why`.
    void stopFor(Stopping why);

    mutable std::mutex mutex_;
    std::condition_variable_any decided_;
    std::optional<bool> decision_;
    std::optional<std::string> answer_;
    std::optional<Report> pending_;
    std::optional<Status> status_;
    std::string title_;
    bool running_{false};
    /// The running install has posted its finished report; later ones are dropped.
    bool over_{false};
    /// Why the player stopped the running job.
    Stopping stopping_{Stopping::No};
    /// Last, so it is stopped and joined before the rest goes.
    std::jthread thread_;
};

} // namespace opensu::app
