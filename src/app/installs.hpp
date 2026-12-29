// installs — the installers by store, the updaters and the uninstaller: which stores opensu
// can install from, and the queue of installs, updates, verifies and uninstalls, which run one at a
// time in the order asked. Updates and uninstalls share their refusals.
#pragma once

#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "config/config.hpp"
#include "epic_install_job.hpp"
#include "fumarole_install_job.hpp"
#include "gog_install_job.hpp"
#include "install_job.hpp"
#include "library/game.hpp"
#include "library/gog_installs.hpp"
#include "plugin_install_job.hpp"
#include "settings/install_folders.hpp"
#include "settings/integrations.hpp"
#include "steam_install_job.hpp"
#include "steam_update_job.hpp"
#include "uninstall_job.hpp"

namespace opensu::app {

class Installs {
  public:
    /// Where a store installs, read when an install starts: nothing leaves the store's own choice.
    using Folders = std::function<std::optional<std::filesystem::path>(library::Source)>;
    /// Whether a launch of this game runs now.
    using Playing = std::function<bool(const library::Game&)>;
    /// Whether a copy of this game is on its way from a paired openSU.
    using Copying = std::function<bool(const library::Game&)>;
    /// The Wine that Windows builds run under here.
    struct Wine {
        /// Whether `game` has no runner to start on; without it, installs never look for Wine.
        std::function<bool(const library::Game& game)> missing;
        /// Starts Wine's download; empty when it started, else why not.
        std::function<std::string()> fetch;
        /// Whether a runner is being looked up, downloaded or unpacked now.
        std::function<bool()> fetching;
        /// Whether the download being fetched is all here, only checked and unpacked now.
        std::function<bool()> arrived;
    };

    /// The program plugins, whose games they install themselves.
    struct Plugins {
        /// The client of the plugin a source is; null while it is off.
        std::function<std::shared_ptr<const plugin::program::Client>(library::Source source)>
            clientOf;
        /// The library's own files, among which a wanted one may be.
        std::function<std::vector<PluginInstallJob::LibraryFile>()> files;
    };

    /// Installs and uninstalls Epic titles with `legendary` and installs GOG titles with gogdl,
    /// each into the folder `folders` names for its store, the build the game stands for
    /// (`library::buildOf`).
    /// `playing` says which game runs, and `copying` which one is being copied here; `nearby`
    /// finds a Steam game on a paired openSU. A Windows build whose `wine` is missing fetches that
    /// first. A plugin's games go through `plugins`.
    Installs(steam::Client& steam, const std::string& legendary, const GogInstallJob::Options& gog,
             const std::string& fumarole, Folders folders, Playing playing, Copying copying,
             NearbyCopy::Finder nearby = {}, Wine wine = {}, Plugins plugins = {});

    /// Where each store `integrations` lists installs when no folder is set: GOG under openSU's
    /// data dir (gogdl's `<data>/gog-games`), Epic where legendary's own default is, Steam
    /// its default library (`steamDefault`, known while Steam runs). A store not listed is not
    /// read.
    [[nodiscard]] static settings::StoreFolders
    ownFolders(const config::Config& config, std::optional<std::filesystem::path> steamDefault,
               const settings::Integrations& integrations);

    enum class Work : std::uint8_t { Install, Update, Verify, Uninstall };

    /// Whether opensu installs from this store.
    [[nodiscard]] static bool supports(library::Source source) noexcept;

    /// Why the folder `game`'s store installs into cannot take an install; empty when it can, or
    /// when the store chooses.
    [[nodiscard]] std::string folderRefusal(library::Source store) const;

    /// Installs `game` through its store, now or after the jobs queued before it. Empty when it
    /// started or waits, else why not: a store opensu cannot install from, a copy of the game on
    /// its way from a paired openSU, or its folder's refusal.
    [[nodiscard]] std::string start(const library::Game& game);

    /// Starts taking over a copy of `game` that another openSU's files filled `folder` with,
    /// built for `platform` ("windows", "linux", "mac"): an Epic game with `legendary import`; a
    /// GOG game by recording the install; a games-folder game needs nothing. Empty when it started
    /// or was taken, else why not; nothing while another job runs or waits.
    [[nodiscard]] std::optional<std::string> adopt(const library::Game& game,
                                                   const std::filesystem::path& folder,
                                                   std::string_view platform);
    /// Updates `game` through its store, now or after the jobs queued before it: Epic with
    /// `legendary update`, GOG with `gogdl update` over its recorded install, Steam by queueing the
    /// update in Steam. Empty when it started or waits, else why not: the refusals an uninstall
    /// has, no update known, Steam not running, a GOG game with no record. A queued job refused
    /// when its turn comes ends failed with the reason.
    [[nodiscard]] std::string update(const library::Game& game);
    /// Checks an installed Steam game's files against Steam's and fetches any missing or wrong,
    /// bringing it to the current build: by Steam where it runs, else by fumarole in place. Now or
    /// after the jobs queued before it; empty when it started or waits, else why not.
    [[nodiscard]] std::string verify(const library::Game& game);

    /// What uninstalling `game` would remove, or why it cannot be now: a ROM, a game that is not
    /// installed or runs, or the store's own refusal.
    [[nodiscard]] Removal removal(const library::Game& game);
    /// Uninstalls `game` from its store, now or after the jobs queued before it; empty when it
    /// started or waits, else why not.
    [[nodiscard]] std::string uninstall(const library::Game& game);

    /// A job waiting for the ones before it.
    struct Waiting {
        library::Source store{library::Source::Steam};
        Work work{Work::Install};
        /// The store's id and the game's title, each with the build of a game that has two
        /// (`library::buildSourceId`, `buildTitle`).
        std::string id{};
        std::string title{};

        bool operator==(const Waiting&) const = default;
    };
    /// The jobs waiting, in the order they run.
    [[nodiscard]] std::vector<Waiting> waiting() const;
    /// Takes `store`'s game `id` off the queue; false when it does not wait.
    bool remove(library::Source store, std::string_view id);

    /// A job the player paused, and how far it was.
    struct Paused {
        Waiting job;
        InstallJob::Status status;
    };
    /// The paused jobs, in the order they were paused.
    [[nodiscard]] std::vector<Paused> paused() const;
    /// Goes on with the paused job of `store`'s game `id`, now or after the jobs queued before it;
    /// empty when it started or waits, else why not.
    [[nodiscard]] std::string resume(library::Source store, std::string_view id);
    /// Ends the paused job of `store`'s game `id`: what a first install downloaded is deleted, and
    /// a game being updated stays as it is on disk.
    void cancelPaused(library::Source store, std::string_view id);

    /// Whether installing `game` here takes a Windows build that runs under Wine, and no Wine is
    /// here yet: its install fetches Wine first.
    [[nodiscard]] bool needsWine(const library::Game& game) const;

    /// True from a start until the job's last report has been taken.
    [[nodiscard]] bool running();
    /// Whether `game` has a job running or waiting.
    [[nodiscard]] bool underWay(const library::Game& game);
    /// The title of the job started last, kept after it ends.
    [[nodiscard]] const std::string& title() const noexcept {
        return title_;
    }
    /// The id of that job's game.
    [[nodiscard]] const std::string& gameId() const noexcept {
        return gameId_;
    }
    /// The game of the job started last, as it was then.
    [[nodiscard]] const library::Game& game() const noexcept {
        return running_.game;
    }

    /// The running job's latest report, once; nothing when there is no news. Once the last report
    /// of a job has been taken, the next call starts the first job waiting.
    [[nodiscard]] std::optional<InstallJob::Report> take();

    /// The player's answer to the licence agreement the install asked about.
    void decide(bool accepted);
    /// The player's answer to the question the job asks (`InstallJob::Status::question`).
    void answer(std::string text);

    /// The job started last and where it stands, kept after it ends; nothing before the first. A
    /// queued job refused when its turn came stands as failed.
    struct Status {
        library::Source store{library::Source::Steam};
        Work work{Work::Install};
        /// Its `appId` is `library::buildSourceId`.
        InstallJob::Status job;
        /// It can be paused and go on later.
        bool pausable{false};
    };
    [[nodiscard]] std::optional<Status> status() const;

    /// Stops the running job; it ends as cancelled, and what a first install downloaded is
    /// deleted.
    void cancel();
    /// Stops the running job, which joins `paused`.
    void pause();

  private:
    struct Request {
        library::Game game;
        Work work{Work::Install};
        /// Deletes what the paused install downloaded instead of running it.
        bool discard{false};
    };
    struct Held {
        Request request;
        InstallJob::Status status;
    };

    /// Whether `held` is `store`'s game `id` (`library::buildSourceId`).
    [[nodiscard]] static bool isFor(const Request& request, library::Source store,
                                    std::string_view id);
    /// Runs `request` now, or queues it behind the jobs before it; empty when it started or waits.
    [[nodiscard]] std::string enqueue(Request request);

    /// Whether `request` can run as far as Wine goes. False while Wine is on its way, which it
    /// starts, or with `refusal` when Wine cannot be had.
    [[nodiscard]] bool wineReady(const Request& request, std::string& refusal);
    /// Ends `request` failed with the reason, as a job that fails at once would.
    void fail(const Request& request, std::string reason);

    /// The job running, or null.
    [[nodiscard]] InstallJob* current();
    /// Why `work` cannot be done to `game` now, by the rules updates and uninstalls share: not a
    /// store game, not installed, or running. Empty when none applies.
    [[nodiscard]] std::string refusal(const library::Game& game, Work work);
    /// Why `work` cannot be asked of `game` at all; empty when it can.
    [[nodiscard]] std::string check(const library::Game& game, Work work);
    /// Runs `work` on `game` now, or queues it behind the jobs before it; empty when it started or
    /// waits, else why not.
    [[nodiscard]] std::string request(const library::Game& game, Work work);
    /// Starts `work` on `game` now; empty when it started, else why not.
    [[nodiscard]] std::string run(const Request& asked);
    [[nodiscard]] std::string runInstall(const library::Game& game, bool discard);
    [[nodiscard]] std::string runUpdate(const library::Game& game);
    [[nodiscard]] std::string runVerify(const library::Game& game);
    /// Has the plugin `game` is from do `work` now; empty when it started, else why not.
    [[nodiscard]] std::string runPlugin(const library::Game& game, Work work, bool discard = false);
    /// Starts the first job waiting, if any; one refused then ends failed with the reason.
    void advance();
    /// Starts `job` on `game` as `work`, or its deletion with `discard`; false while it runs.
    bool begin(InstallJob& job, const library::Game& game, Work work, bool discard = false);

    /// Whether Steam runs and can be asked.
    std::function<bool()> steamReady_;
    /// Whether Steam runs or is starting: without it, fumarole takes a Steam game's install.
    std::function<bool()> steamComes_;
    SteamInstallJob steam_;
    SteamUpdateJob steamUpdate_;
    EpicInstallJob epic_;
    GogInstallJob gog_;
    /// A Steam game fumarole runs, or any Steam game while no Steam client does here.
    FumaroleInstallJob fumarole_;
    /// Whether fumarole is here, to stand in for a Steam client that does not run.
    bool hasFumarole_;
    UninstallJob uninstall_;
    PluginInstallJob plugin_;
    library::gog::InstallRecords gogRecords_;
    Folders folders_;
    Playing playing_;
    Copying copying_;
    Wine wine_;
    Plugins plugins_;
    /// The first job waiting waits for Wine; `wineAsked_` once its download was started for it.
    bool wineWaits_{false};
    bool wineAsked_{false};
    std::string title_;
    std::string gameId_;
    /// Its `library::buildSourceId`.
    std::string jobId_;
    /// The job started last, its store and what it does.
    InstallJob* last_{nullptr};
    library::Source lastStore_{library::Source::Steam};
    Work lastWork_{Work::Install};
    /// The job started last, for when it is paused.
    Request running_;
    std::deque<Request> queue_;
    std::vector<Held> paused_;
    /// A queued job refused when its turn came: where it stands, and its report until taken.
    std::optional<InstallJob::Status> refused_;
    std::optional<InstallJob::Report> refusedReport_;
    /// Counts refused jobs, so the board tells each apart.
    std::uint64_t refusals_{0};
};

} // namespace opensu::app
