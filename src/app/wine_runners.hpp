// wine_runners — keeping openSU's own Wine runners current off the main loop: the latest
// GE-Proton and umu-launcher downloaded, checked and unpacked under `<data>/wine` (`ge_proton`,
// `umu`, `runtime_archive`), and the umu database's listing kept beside them (`umu_database`),
// checked in the background at start and daily while GOG or Epic is signed in and the player keeps
// GE-Proton up to date, and on "Check now"; a launch never waits for it and picks a build up once
// installed. On a Mac it checks along the line of releases the player's games run on, the Rosetta
// builds or the arm64 Wine (`ge_proton::Line`), and an arm64 Wine that runs them is followed by the
// next release. After a check, while the player keeps GE-Proton up to date, the builds past the
// newest two are removed unless a game runs on one or is set to it, which keeps it with the reason.
// Also runs a Windows program through a runner for Settings' "Test" row. One job at a time, with
// progress and cancel for the Downloads page. A hidden run reads what is installed and changes
// nothing: no check, download, removal or test.
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include "library/emulator_release.hpp"
#include "library/ge_proton.hpp"
#include "library/runtime_archive.hpp"
#include "library/wine.hpp"
#include "net/hold.hpp"
#include "net/web_client.hpp"
#include "observe/observable.hpp"

namespace opensu::app {

class WineRunners {
  public:
    using Clock = std::chrono::steady_clock;

    /// Why each GE-Proton build may not be removed, by its folder: a game runs on it, games are
    /// pinned to it, the player picked it.
    using InUse = std::map<std::filesystem::path, std::string>;

    /// The arm64 Wine that ran the player's games gave way to its next release.
    struct Moved {
        /// The Wine binaries.
        std::filesystem::path from;
        std::filesystem::path to;
        /// Someone had unpacked `from` by hand; openSU keeps it from now on.
        bool byHand{false};
    };

    struct Hooks {
        /// Tells the player something; `error` marks a failure.
        std::function<void(const std::string& text, bool error)> say;
        /// The installed runners changed: runner lists are read again.
        std::function<void()> changed;
        /// Whether GOG or Epic is signed in, which the background check waits for.
        std::function<bool()> wanted;
        /// Whether openSU keeps GE-Proton up to date by itself; off, it checks only when
        /// asked and removes nothing.
        std::function<bool()> keepCurrent;
        /// The builds that must stay. Main loop only.
        std::function<InUse()> inUse;
        /// Whether a game runs or a prefix is updated now, which keeps every umu-launcher install.
        std::function<bool()> gameRunning;
        /// The Wine binary games run under when the player picked it or openSU downloaded it; empty
        /// for another. Main loop only.
        std::function<std::filesystem::path()> chosen{};
        std::function<void(const Moved&)> moved{};
    };

    /// The job running now.
    struct Progress {
        /// `ge-proton` or `umu-launcher`.
        std::string id;
        /// The release as the player reads it: `GE-Proton 11-11`, `umu-launcher 1.4.4`.
        std::string name;
        library::ArchiveStage stage{library::ArchiveStage::Downloading};
        std::uint64_t received{0};
        /// 0 until the size is known.
        std::uint64_t total{0};
        /// The player paused it.
        bool paused{false};
    };

    /// How the last install ended.
    struct Finished {
        enum class Outcome : std::uint8_t { Installed, Cancelled, Failed };
        std::uint64_t serial{0};
        std::string id;
        std::string name;
        Outcome outcome{Outcome::Installed};
        std::string text;
    };

    /// One installed piece with its size.
    struct Piece {
        std::string name;
        std::filesystem::path dir;
        /// 0 until measured.
        std::uint64_t bytes{0};

        bool operator==(const Piece&) const = default;
    };

    /// What is installed and how the checks went, for Settings › Runners › Wine.
    struct Look {
        /// openSU's GE-Proton builds, newest first.
        std::vector<Piece> builds;
        std::optional<Piece> umu;
        /// The Steam Linux Runtime umu fetched.
        std::optional<Piece> steamRuntime;
        /// GE-Proton builds a rotation kept past the newest two, with why.
        std::map<std::string, std::string> kept;
        bool checking{false};
        /// The last check's outcome in words; empty before the first.
        std::string lastCheck;
        /// The last test run's outcome; empty before the first.
        std::string lastTest;
        bool testing{false};

        bool operator==(const Look&) const = default;
    };
    /// The job running now, by whole percents.
    struct Step {
        std::string name;
        library::ArchiveStage stage{library::ArchiveStage::Downloading};
        /// 0 to 100; nothing while the size is unknown.
        std::optional<int> percent;

        bool operator==(const Step&) const = default;
    };
    struct Standing {
        std::optional<Step> running;
        Look look;

        bool operator==(const Standing&) const = default;
    };

    /// `geApi` is the GE-Proton release JSON (`Config::geProtonRelease`; empty for the latest);
    /// `hidden` makes it read only; `mac` is the macOS it runs on, nothing elsewhere.
    WineRunners(std::filesystem::path dataDir, std::filesystem::path cacheDir, std::string geApi,
                bool hidden, Hooks hooks,
                std::optional<library::ge_proton::MacVersion> mac = library::ge_proton::thisMac());
    ~WineRunners();
    WineRunners(const WineRunners&) = delete;
    WineRunners& operator=(const WineRunners&) = delete;

    /// Starts the check when it is due and rotates after a check, both only while `keepCurrent`
    /// and never in a hidden run;
    /// hands ended jobs to the hooks, sweeps what a rotation removed and measures again when a
    /// game ends. Main loop only.
    void service(Clock::time_point now);
    /// Checks now, the player asking; refused, with the reason, while a job runs or in a hidden
    /// run.
    [[nodiscard]] std::string checkNow();
    /// Gets the Wine a game waits for: a check that runs already becomes the player's, else as
    /// `checkNow`. Empty when Wine is on its way.
    [[nodiscard]] std::string fetch();
    /// Downloads the newest arm64 Wine, the player asking; refused as `checkNow`, off a Mac and on
    /// one it does not start on.
    [[nodiscard]] std::string getArm64();
    /// Stops the running download; what is installed stays.
    void cancel();
    /// Pauses the running download, or lets it go on.
    void pause(bool paused);
    /// Runs `command` (`env NAME=value ... program args`) as the test of a runner, its output
    /// logged; refused, with the reason, while a job runs or in a hidden run.
    [[nodiscard]] std::string test(std::string runner, std::vector<std::string> command);

    [[nodiscard]] bool busy() const;
    [[nodiscard]] std::optional<Progress> progress() const;
    /// The GE-Proton build being downloaded or unpacked now, if one is.
    [[nodiscard]] std::optional<Progress> runnerDownload() const;
    [[nodiscard]] std::optional<Finished> lastFinished() const;
    /// The running job and what is installed as of the last `service`, to watch. Main loop only.
    [[nodiscard]] const observe::Observable<Standing>& observed() const noexcept {
        return standing_;
    }
    /// The newest `umu-run`, or empty.
    [[nodiscard]] std::filesystem::path umuRun() const;
    [[nodiscard]] const std::filesystem::path& dataDir() const noexcept {
        return dataDir_;
    }
    [[nodiscard]] const std::optional<library::ge_proton::MacVersion>& mac() const noexcept {
        return mac_;
    }
    /// The line of releases the runner `wine` is of.
    [[nodiscard]] library::ge_proton::Line lineOf(const std::filesystem::path& wine) const;
    /// The line of releases a check follows. Main loop only.
    [[nodiscard]] library::ge_proton::Line line() const;

  private:
    using Job = std::function<void(const std::stop_token&)>;
    /// Who started a check: a `Scheduled` check's failures are logged, not shown.
    enum class CheckMode : std::uint8_t { Scheduled, Asked };

    /// What a check looks up, set on the main loop.
    struct Order {
        /// The line games run on first.
        std::vector<library::ge_proton::Line> lines;
        std::filesystem::path chosen;
        /// `chosen` is an arm64 Wine someone unpacked by hand.
        bool byHand{false};
    };

    /// Starts `job`, a check if `check` says whose, on the job thread; false while one runs.
    bool start(Job job, std::optional<CheckMode> check = {});
    [[nodiscard]] Order order() const;
    [[nodiscard]] std::string check(CheckMode mode, const Order& order);
    void runCheck(const std::stop_token& stop, const Order& order);
    /// Looks up the latest release of `line` and installs it unless it is installed; false when it
    /// failed.
    bool update(const std::stop_token& stop, library::ge_proton::Line line, const Order& order);
    /// The tarball of this machine's own line `release` with its published SHA-512; nothing when it
    /// has none.
    std::optional<library::RuntimeArchive>
    checkedArchive(const std::stop_token& stop, const library::roms::EmulatorRelease& releases,
                   const library::roms::ReleaseAsset& release);
    /// The arm64 release `published` is in `dir`: notes it, and has the runner games run on follow.
    void arrived(const std::filesystem::path& dir, const std::string& published, const Order& order,
                 const std::filesystem::path& newestBefore);
    /// Installs the latest umu-launcher unless it is installed; false when it failed.
    bool updateUmu(const std::stop_token& stop);
    /// Keeps the umu database's listing (`library::umu`); false when it failed.
    bool updateDatabase(const std::stop_token& stop);
    /// A check could not finish: shown on Downloads unless the check is `Scheduled`, then only
    /// logged, so a refused lookup waits for the next scheduled check.
    void checkFailed(const std::string& id, const std::string& name, const std::string& text);
    /// Installs `archive` into `into` as the job `id` named `name`.
    bool install(const std::stop_token& stop, const std::string& id, const std::string& name,
                 const library::RuntimeArchive& archive, const std::filesystem::path& into);
    void runTest(const std::stop_token& stop, const std::string& runner,
                 const std::vector<std::string>& command);
    /// Measures what is installed into `look_`.
    void measure();
    void ended(Finished::Outcome outcome, const std::string& id, const std::string& name,
               std::string text);
    /// Removes the builds past the newest two that nothing uses, and old umu-launcher installs.
    /// Main loop only.
    void rotate();
    void sweep();
    /// Puts what moved since the last call in `standing_`. Main loop only.
    void publish();

    std::filesystem::path dataDir_;
    /// Where release listings are kept.
    std::filesystem::path cacheDir_;
    std::string geApi_;
    bool hidden_;
    Hooks hooks_;
    std::optional<library::ge_proton::MacVersion> mac_;
    net::WebClient web_;

    mutable std::mutex mutex_;
    std::optional<Progress> progress_;
    std::optional<Finished> finished_;
    std::vector<Finished> news_;
    std::vector<Moved> moves_;
    Look look_;
    /// `look_` changed since the loop last took it.
    bool lookMoved_{false};
    bool running_{false};
    /// The running check, `Asked` once the player waits for it; nothing while none runs.
    std::optional<CheckMode> check_;
    bool checked_{false};
    /// Why the running check failed; empty while it has not.
    std::string checkFailure_;
    /// `measure` ran since the loop last looked.
    bool measured_{false};
    /// A game ran at the last `service`: umu fetches the Steam Linux Runtime on a Proton launch.
    bool gameWasRunning_{false};
    std::uint64_t serial_{0};
    observe::Observable<Standing> standing_;
    std::optional<Clock::time_point> nextCheck_;
    /// Last, so they stop before what they use goes.
    /// Holds the running download while the player pauses it.
    net::Hold hold_;
    std::jthread job_;
    std::jthread sweeper_;
};

} // namespace opensu::app
