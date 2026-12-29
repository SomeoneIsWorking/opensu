#include "installs.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "library/epic.hpp"
#include "library/game_builds.hpp"
#include "library/gog_installs.hpp"
#include "library/store_builds.hpp"
#include "settings/install_folders.hpp"

namespace opensu::app {
namespace {

/// Where `steam` has the update of `appId`. An item Steam lists out of its queue, neither running
/// nor waiting its turn, is one it dropped.
SteamUpdateJob::Look lookAt(const steam::Client& steam, const std::string& appId) {
    SteamUpdateJob::Look look;
    for (const steam::Download& download : steam.downloads()) {
        if (download.appId == appId && (download.active || download.queueIndex >= 0)) {
            look.queued = download.progress;
        }
    }
    look.app = steam.appUpdate(appId);
    return look;
}

/// Whether installing `game` takes its Windows build where it has this OS's own too.
bool takesWindows(const library::Game& game) {
    return library::buildOf(game) == library::StoreBuild::Windows;
}

} // namespace

Installs::Installs(steam::Client& steam, const std::string& legendary,
                   const GogInstallJob::Options& gog, const std::string& fumarole, Folders folders,
                   Playing playing, Copying copying, NearbyCopy::Finder nearby, Wine wine,
                   Plugins plugins)
    : steamReady_{[&steam] {
          return steam.state() == launch::SteamState::Ready;
      }},
      steamComes_{[&steam] {
          const launch::SteamState state = steam.state();
          return state == launch::SteamState::Ready || state == launch::SteamState::Initializing;
      }},
      steam_{steam}, steamUpdate_{SteamUpdateJob::Hooks{.ready = steamReady_,
                                                        .look =
                                                            [&steam](const std::string& appId) {
                                                                return lookAt(steam, appId);
                                                            }},
                                  steam.downloadControl()},
      epic_{legendary}, gog_{gog}, fumarole_{fumarole, std::move(nearby)},
      hasFumarole_{!fumarole.empty()}, uninstall_{steam, legendary, fumarole, gog.dataDir},
      gogRecords_{library::gog::Paths::under(gog.dataDir).records}, folders_{std::move(folders)},
      playing_{std::move(playing)}, copying_{std::move(copying)}, wine_{std::move(wine)},
      plugins_{std::move(plugins)} {
}

bool Installs::supports(library::Source source) noexcept {
    return source.info().installs;
}

settings::StoreFolders Installs::ownFolders(const config::Config& config,
                                            std::optional<std::filesystem::path> steamDefault,
                                            const settings::Integrations& integrations) {
    settings::StoreFolders own;
    if (integrations.gog) {
        own.emplace(library::Source::Gog, library::gog::Paths::under(config.dataDir).games);
    }
    if (integrations.epic) {
        own.emplace(library::Source::Epic,
                    library::epic::legendaryInstallDir(config.legendaryConfigDir, config.home));
    }
    if (steamDefault && integrations.lists(library::Source::Steam)) {
        own.emplace(library::Source::Steam, std::move(*steamDefault));
    }
    return own;
}

std::string Installs::folderRefusal(library::Source store) const {
    const std::optional<std::filesystem::path> folder = folders_(store);
    return folder ? settings::refusal(*folder) : std::string{};
}

std::string Installs::start(const library::Game& game) {
    return request(game, Work::Install);
}

std::string Installs::runInstall(const library::Game& game, bool discard) {
    InstallJob* job = nullptr;
    const std::optional<std::filesystem::path> folder = folders_(game.source);
    if (std::string refused = folder && !discard ? settings::refusal(*folder) : std::string{};
        !refused.empty()) {
        return refused;
    }
    fumarole_.setInto(folder);
    epic_.setImport(std::nullopt);
    if (game.source == library::Source::Steam &&
        (game.fromFumarole || (hasFumarole_ && !steamComes_()))) {
        fumarole_.setBuilds(game.builds, takesWindows(game));
        job = &fumarole_;
    } else if (game.source == library::Source::Steam) {
        steam_.setFolder(folder);
        job = &steam_;
    } else if (game.source == library::Source::Epic) {
        epic_.setFolder(folder);
        epic_.setUpdate(false);
        job = &epic_;
    } else if (game.source == library::Source::Gog) {
        gog_.setBuilds(game.builds, takesWindows(game));
        gog_.setFolder(folder);
        gog_.setUpdate(std::nullopt);
        job = &gog_;
    }
    if (job == nullptr || !begin(*job, game, Work::Install, discard)) {
        return OPENSU_DISPLAY_NAME " can't install " + game.title + " yet.";
    }
    return {};
}

std::optional<std::string> Installs::adopt(const library::Game& game,
                                           const std::filesystem::path& folder,
                                           std::string_view platform) {
    if (running() || !queue_.empty()) {
        return std::nullopt;
    }
    if (std::shared_ptr<const plugin::program::Client> client =
            plugins_.clientOf ? plugins_.clientOf(game.source) : nullptr;
        client != nullptr && client->can("place")) {
        plugin_.set(std::move(client), PluginInstallJob::Task::Install, {}, {.copy = folder});
        return begin(plugin_, game, Work::Install) ? std::optional<std::string>{std::string{}}
                                                   : std::nullopt;
    }
    if (game.source == library::Source::Epic) {
        fumarole_.setFolder(std::nullopt);
        epic_.setUpdate(false);
        epic_.setFolder(std::nullopt);
        epic_.setImport(EpicInstallJob::Import{folder, platform == "mac" ? "Mac" : "Windows"});
        return begin(epic_, game, Work::Install) ? std::optional<std::string>{std::string{}}
                                                 : std::nullopt;
    }
    if (game.source == library::Source::Gog) {
        library::gog::Installed installed{folder,
                                          platform == "mac" ? "osx" : std::string{platform}};
        installed.build = library::gog::installedBuild(installed, game.sourceId);
        try {
            gogRecords_.add(game.sourceId, installed);
        } catch (const std::runtime_error& error) {
            return OPENSU_DISPLAY_NAME " couldn't keep a record of the GOG install. " +
                   std::string{error.what()};
        }
        return std::string{};
    }
    if (game.source == library::Source::Own) {
        return std::string{};
    }
    return OPENSU_DISPLAY_NAME " can't take over copies of that game.";
}

bool Installs::begin(InstallJob& job, const library::Game& game, Work work, bool discard) {
    std::string title = library::buildTitle(game);
    if (!(discard ? job.startDiscard(game.sourceId, title) : job.start(game.sourceId, title))) {
        return false;
    }
    running_ = Request{.game = game, .work = work};
    title_ = std::move(title);
    gameId_ = game.id;
    jobId_ = library::buildSourceId(game);
    last_ = &job;
    refused_.reset();
    refusedReport_.reset();
    lastStore_ = game.source;
    lastWork_ = work;
    return true;
}

std::string Installs::update(const library::Game& game) {
    return request(game, Work::Update);
}

std::string Installs::runUpdate(const library::Game& game) {
    InstallJob* job = nullptr;
    if (game.source == library::Source::Steam) {
        if (!steamReady_() && !game.fromFumarole && !hasFumarole_) {
            return "Steam isn't running.";
        }
        if (game.fromFumarole || !steamReady_()) {
            // fumarole runs it, or no Steam client does here: fumarole updates the build installed,
            // a Steam install's included, in its folder.
            fumarole_.setBuilds(game.builds, game.windowsInstall);
            fumarole_.setUpdate(game.windowsInstall);
            fumarole_.setFolder(game.installFolder.empty() ? std::nullopt
                                                           : std::optional{game.installFolder});
            job = &fumarole_;
        } else {
            steamUpdate_.setVerify(false);
            job = &steamUpdate_;
        }
    } else if (game.source == library::Source::Epic) {
        epic_.setUpdate(true);
        job = &epic_;
    } else if (game.source == library::Source::Gog) {
        std::optional<library::gog::Installed> record;
        try {
            record = gogRecords_.of(game);
        } catch (const std::runtime_error& error) {
            return error.what();
        }
        if (!record) {
            return OPENSU_DISPLAY_NAME " has no record of the GOG install.";
        }
        gog_.setUpdate(std::move(record));
        job = &gog_;
    }
    if (job == nullptr || !begin(*job, game, Work::Update)) {
        return OPENSU_DISPLAY_NAME " can't update " + game.title + " yet.";
    }
    return {};
}

std::string Installs::runPlugin(const library::Game& game, Work work, bool discard) {
    std::shared_ptr<const plugin::program::Client> client = plugins_.clientOf(game.source);
    if (client == nullptr) {
        return std::string{library::label(game.source)} + " is off in Settings > Plugins.";
    }
    if (plugin_.running()) {
        return OPENSU_DISPLAY_NAME " can't do that to " + game.title + " yet.";
    }
    const PluginInstallJob::Task task = work == Work::Install  ? PluginInstallJob::Task::Install
                                        : work == Work::Update ? PluginInstallJob::Task::Update
                                                               : PluginInstallJob::Task::Uninstall;
    plugin::program::Place place;
    if (task == PluginInstallJob::Task::Install && !discard && client->can("place")) {
        place.into = folders_(game.source).value_or(std::filesystem::path{});
        if (std::string refused =
                place.into.empty() ? std::string{} : settings::refusal(place.into);
            !refused.empty()) {
            return refused;
        }
    }
    plugin_.set(std::move(client), task,
                task == PluginInstallJob::Task::Uninstall || discard
                    ? std::vector<PluginInstallJob::LibraryFile>{}
                    : plugins_.files(),
                std::move(place));
    static_cast<void>(begin(plugin_, game, work, discard));
    return {};
}

std::string Installs::verify(const library::Game& game) {
    return request(game, Work::Verify);
}

std::string Installs::runVerify(const library::Game& game) {
    InstallJob* job = nullptr;
    if (game.fromFumarole || (!steamReady_() && hasFumarole_)) {
        // fumarole checks every chunk of the build in its folder, keeping what is right.
        fumarole_.setBuilds(game.builds, game.windowsInstall);
        fumarole_.setUpdate(game.windowsInstall);
        fumarole_.setFolder(game.installFolder.empty() ? std::nullopt
                                                       : std::optional{game.installFolder});
        job = &fumarole_;
    } else if (steamReady_()) {
        steamUpdate_.setVerify(true);
        job = &steamUpdate_;
    } else {
        return "Steam isn't running.";
    }
    if (!begin(*job, game, Work::Verify)) {
        return OPENSU_DISPLAY_NAME " can't check " + game.title + "'s files yet.";
    }
    return {};
}

std::string Installs::check(const library::Game& game, Work work) {
    switch (work) {
    case Work::Install:
        if (!supports(game.source)) {
            return OPENSU_DISPLAY_NAME " can't install " +
                   std::string{library::label(game.source)} + " games yet.";
        }
        return copying_(game) ? "It is being copied from another device." : std::string{};
    case Work::Update:
        if (std::string refused = refusal(game, work); !refused.empty()) {
            return refused;
        }
        return game.updateAvailable ? std::string{} : game.title + " is up to date.";
    case Work::Verify:
        if (std::string refused = refusal(game, work); !refused.empty()) {
            return refused;
        }
        return game.source.info().verifies
                   ? std::string{}
                   : std::string{"Only Steam games can have their files checked here."};
    case Work::Uninstall:
        return removal(game).refusal;
    }
    return {};
}

std::string Installs::request(const library::Game& game, Work work) {
    if (std::string refused = check(game, work); !refused.empty()) {
        return refused;
    }
    if (underWay(game)) {
        return {};
    }
    std::erase_if(paused_, [&game](const Held& held) {
        return isFor(held.request, game.source, library::buildSourceId(game));
    });
    return enqueue(Request{.game = game, .work = work});
}

bool Installs::needsWine(const library::Game& game) const {
    if (library::windowsBuildsNative || !wine_.missing) {
        return false;
    }
    bool windows = false;
    if (game.source == library::Source::Steam) {
        windows = (game.fromFumarole || (hasFumarole_ && !steamComes_())) &&
                  library::fumaroleInstallOs(game.builds, takesWindows(game)) == "windows";
    } else if (game.source == library::Source::Gog) {
        windows = library::gogInstallPlatform(game.builds, takesWindows(game)) == "windows";
    } else if (game.source == library::Source::Epic) {
        windows = !library::hasOwnBuild(game.builds);
    }
    return windows && wine_.missing(game);
}

bool Installs::wineReady(const Request& request, std::string& refusal) {
    const bool coming = wine_.fetching && wine_.fetching() && !(wine_.arrived && wine_.arrived());
    if (wineWaits_ && coming) {
        return false;
    }
    if (request.work != Work::Install || request.discard || !needsWine(request.game)) {
        wineWaits_ = false;
        wineAsked_ = false;
        return true;
    }
    wineWaits_ = true;
    if (coming) {
        return false;
    }
    if (wine_.fetching()) {
        // Some Android systems freeze an app with the screen off once nothing downloads.
        wineWaits_ = false;
        wineAsked_ = false;
        return true;
    }
    if (!wineAsked_) {
        wineAsked_ = true;
        refusal = wine_.fetch();
    } else {
        refusal = "It needs Wine, which could not be downloaded";
    }
    if (!refusal.empty()) {
        wineWaits_ = false;
        wineAsked_ = false;
    }
    return false;
}

std::string Installs::enqueue(Request request) {
    if (running() || !queue_.empty() ||
        (request.work == Work::Install && !request.discard && needsWine(request.game))) {
        queue_.push_back(std::move(request));
        return {};
    }
    return run(request);
}

bool Installs::isFor(const Request& request, library::Source store, std::string_view id) {
    return request.game.source == store && library::buildSourceId(request.game) == id;
}

std::vector<Installs::Paused> Installs::paused() const {
    std::vector<Paused> list;
    list.reserve(paused_.size());
    for (const Held& held : paused_) {
        list.push_back(Paused{.job = Waiting{.store = held.request.game.source,
                                             .work = held.request.work,
                                             .id = library::buildSourceId(held.request.game),
                                             .title = library::buildTitle(held.request.game)},
                              .status = held.status});
    }
    return list;
}

std::string Installs::resume(library::Source store, std::string_view id) {
    const auto found = std::ranges::find_if(paused_, [store, id](const Held& held) {
        return isFor(held.request, store, id);
    });
    if (found == paused_.end()) {
        return {};
    }
    Request request = std::move(found->request);
    paused_.erase(found);
    return enqueue(std::move(request));
}

void Installs::cancelPaused(library::Source store, std::string_view id) {
    const auto found = std::ranges::find_if(paused_, [store, id](const Held& held) {
        return isFor(held.request, store, id);
    });
    if (found == paused_.end()) {
        return;
    }
    Request request = std::move(found->request);
    paused_.erase(found);
    if (request.work == Work::Install) {
        request.discard = true;
        static_cast<void>(enqueue(std::move(request)));
    }
}

std::string Installs::run(const Request& asked) {
    const library::Game& game = asked.game;
    const Work work = asked.work;
    if (asked.discard) {
        return game.source.info().plugin ? runPlugin(game, work, true) : runInstall(game, true);
    }
    if (std::string refused = check(game, work); !refused.empty()) {
        return refused;
    }
    if (game.source.info().plugin) {
        return runPlugin(game, work);
    }
    switch (work) {
    case Work::Install:
        return runInstall(game, false);
    case Work::Update:
        return runUpdate(game);
    case Work::Verify:
        return runVerify(game);
    case Work::Uninstall:
        uninstall_.setGame(game, folders_(game.source));
        return begin(uninstall_, game, Work::Uninstall)
                   ? std::string{}
                   : OPENSU_DISPLAY_NAME " can't uninstall " + game.title + " yet.";
    }
    return {};
}

void Installs::advance() {
    if (queue_.empty()) {
        return;
    }
    std::string refused;
    const bool ready = wineReady(queue_.front(), refused);
    if (!ready && refused.empty()) {
        return;
    }
    const Request next = std::move(queue_.front());
    queue_.pop_front();
    if (ready) {
        refused = run(next);
    }
    if (!refused.empty()) {
        fail(next, std::move(refused));
    }
}

void Installs::fail(const Request& request, std::string reason) {
    title_ = library::buildTitle(request.game);
    gameId_ = request.game.id;
    jobId_ = library::buildSourceId(request.game);
    last_ = nullptr;
    lastStore_ = request.game.source;
    lastWork_ = request.work;
    refused_ = InstallJob::Status{.serial = ++refusals_,
                                  .appId = jobId_,
                                  .title = title_,
                                  .phase = InstallJob::Phase::Failed,
                                  .line = {},
                                  .fraction = {},
                                  .failure = reason};
    refusedReport_ = InstallJob::Report{.finished = true, .failure = std::move(reason)};
}

std::vector<Installs::Waiting> Installs::waiting() const {
    std::vector<Waiting> list;
    list.reserve(queue_.size());
    for (const Request& queued : queue_) {
        if (queued.discard) {
            continue;
        }
        list.push_back(Waiting{.store = queued.game.source,
                               .work = queued.work,
                               .id = library::buildSourceId(queued.game),
                               .title = library::buildTitle(queued.game)});
    }
    return list;
}

bool Installs::remove(library::Source store, std::string_view id) {
    return std::erase_if(queue_, [store, id](const Request& queued) {
               return !queued.discard && isFor(queued, store, id);
           }) > 0;
}

bool Installs::underWay(const library::Game& game) {
    const std::string id = library::buildSourceId(game);
    if (std::ranges::any_of(queue_, [&game, &id](const Request& queued) {
            return isFor(queued, game.source, id);
        })) {
        return true;
    }
    if (!running() || last_ == nullptr) {
        return false;
    }
    return lastStore_ == game.source && last_->status() && jobId_ == id;
}

std::string Installs::refusal(const library::Game& game, Work work) {
    if (game.source.info().plugin && !supports(game.source)) {
        return std::string{library::label(game.source)} + " doesn't install or remove games.";
    }
    if (!supports(game.source)) {
        return work == Work::Uninstall ? OPENSU_DISPLAY_NAME " never deletes ROMs."
                                       : OPENSU_DISPLAY_NAME " doesn't update ROMs.";
    }
    if (!game.installed) {
        return game.title + " isn't installed.";
    }
    if (playing_(game)) {
        return game.title + " is running.";
    }
    return {};
}

Removal Installs::removal(const library::Game& game) {
    if (std::string refused = refusal(game, Work::Uninstall); !refused.empty()) {
        return Removal{.refusal = std::move(refused)};
    }
    if (game.source.info().plugin) {
        return Removal{.what = std::string{library::label(game.source)} + " uninstalls it"};
    }
    return uninstall_.removal(game, folders_(game.source));
}

std::string Installs::uninstall(const library::Game& game) {
    return request(game, Work::Uninstall);
}

std::optional<Installs::Status> Installs::status() const {
    if (refused_) {
        return Status{.store = lastStore_, .work = lastWork_, .job = *refused_};
    }
    if (last_ == nullptr) {
        return std::nullopt;
    }
    std::optional<InstallJob::Status> job = last_->status();
    if (!job) {
        return std::nullopt;
    }
    job->appId = jobId_;
    // Steam pauses its own downloads, not every plugin goes on after a stop, and a check or an
    // uninstall is not stopped half way.
    const bool pausable = last_ != &steam_ && last_ != &steamUpdate_ &&
                          (last_ != &plugin_ || plugin_.resumes()) &&
                          (lastWork_ == Work::Install || lastWork_ == Work::Update);
    return Status{
        .store = lastStore_, .work = lastWork_, .job = std::move(*job), .pausable = pausable};
}

void Installs::cancel() {
    if (InstallJob* job = current()) {
        job->cancel();
    }
}

void Installs::pause() {
    if (InstallJob* job = current()) {
        job->pause();
    }
}

InstallJob* Installs::current() {
    if (steam_.running()) {
        return &steam_;
    }
    if (steamUpdate_.running()) {
        return &steamUpdate_;
    }
    if (epic_.running()) {
        return &epic_;
    }
    if (gog_.running()) {
        return &gog_;
    }
    if (fumarole_.running()) {
        return &fumarole_;
    }
    if (plugin_.running()) {
        return &plugin_;
    }
    return uninstall_.running() ? &uninstall_ : nullptr;
}

bool Installs::running() {
    return current() != nullptr;
}

std::optional<InstallJob::Report> Installs::take() {
    if (refusedReport_) {
        return std::exchange(refusedReport_, std::nullopt);
    }
    if (!running()) {
        advance();
        if (refusedReport_) {
            return std::exchange(refusedReport_, std::nullopt);
        }
    }
    InstallJob* job = current();
    if (job == nullptr) {
        return std::nullopt;
    }
    std::optional<InstallJob::Report> report = job->take();
    if (report && report->paused) {
        paused_.push_back(
            Held{.request = running_, .status = job->status().value_or(InstallJob::Status{})});
    }
    return report;
}

void Installs::decide(bool accepted) {
    if (InstallJob* job = current()) {
        job->decide(accepted);
    }
}

void Installs::answer(std::string text) {
    if (InstallJob* job = current()) {
        job->answer(std::move(text));
    }
}

} // namespace opensu::app
