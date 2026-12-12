#include "installs.hpp"

#include <stdexcept>
#include <utility>

#include "library/epic.hpp"
#include "library/gog_installs.hpp"
#include "settings/install_folders.hpp"

namespace opensu::app {

Installs::Installs(steam::Client& steam, const std::string& legendary,
                   const GogInstallJob::Options& gog, const std::string& fumarole, Folders folders,
                   WindowsBuild windowsBuild, Playing playing)
    : steamReady_{[&steam] {
          return steam.state() == launch::SteamState::Ready;
      }},
      steam_{steam}, steamUpdate_{steamReady_, steam.downloadControl()}, epic_{legendary},
      gog_{gog}, fumarole_{fumarole}, hasFumarole_{!fumarole.empty()},
      uninstall_{steam, legendary, fumarole, gog.dataDir},
      gogRecords_{library::gog::Paths::under(gog.dataDir).records}, folders_{std::move(folders)},
      windowsBuild_{std::move(windowsBuild)}, playing_{std::move(playing)} {
}

bool Installs::supports(library::Source source) noexcept {
    return source == library::Source::Steam || source == library::Source::Epic ||
           source == library::Source::Gog;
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

bool Installs::start(const library::Game& game) {
    if (running()) {
        return false;
    }
    if (!supports(game.source)) {
        return false;
    }
    InstallJob* job = nullptr;
    const std::optional<std::filesystem::path> folder = folders_(game.source);
    fumarole_.setFolder(std::nullopt);
    epic_.setImport(std::nullopt);
    if (game.source == library::Source::Steam && game.fromFumarole) {
        fumarole_.setBuilds(game.builds, windowsBuild_(game));
        job = &fumarole_;
    } else if (game.source == library::Source::Steam) {
        steam_.setFolder(folder);
        job = &steam_;
    } else if (game.source == library::Source::Epic) {
        epic_.setFolder(folder);
        epic_.setUpdate(false);
        job = &epic_;
    } else if (game.source == library::Source::Gog) {
        gog_.setBuilds(game.builds, windowsBuild_(game));
        gog_.setFolder(folder);
        gog_.setUpdate(std::nullopt);
        job = &gog_;
    }
    return job != nullptr && begin(*job, game, Work::Install);
}

std::optional<std::string> Installs::adopt(const library::Game& game,
                                           const std::filesystem::path& folder,
                                           std::string_view platform) {
    if (running()) {
        return std::nullopt;
    }
    switch (game.source) {
    case library::Source::Steam:
        epic_.setImport(std::nullopt);
        fumarole_.setFolder(folder);
        fumarole_.setBuilds({}, false);
        return begin(fumarole_, game, Work::Install) ? std::optional<std::string>{std::string{}}
                                                     : std::nullopt;
    case library::Source::Epic:
        fumarole_.setFolder(std::nullopt);
        epic_.setUpdate(false);
        epic_.setFolder(std::nullopt);
        epic_.setImport(EpicInstallJob::Import{folder, platform == "mac" ? "Mac" : "Windows"});
        return begin(epic_, game, Work::Install) ? std::optional<std::string>{std::string{}}
                                                 : std::nullopt;
    case library::Source::Gog: {
        library::gog::Installed installed{folder,
                                          platform == "mac" ? "osx" : std::string{platform}};
        installed.build = library::gog::installedBuild(installed, game.sourceId);
        try {
            gogRecords_.add(game.sourceId, installed);
        } catch (const std::runtime_error& error) {
            return "cannot record the GOG install: " + std::string{error.what()};
        }
        return std::string{};
    }
    case library::Source::Own:
        return std::string{};
    case library::Source::Rom:
    case library::Source::Remote:
        break;
    }
    return OPENSU_DISPLAY_NAME " does not take over copies of that game";
}

bool Installs::begin(InstallJob& job, const library::Game& game, Work work) {
    if (!job.start(game.sourceId, game.title)) {
        return false;
    }
    title_ = game.title;
    last_ = &job;
    lastStore_ = game.source;
    lastWork_ = work;
    return true;
}

std::string Installs::update(const library::Game& game) {
    if (std::string refused = refusal(game, Work::Update); !refused.empty()) {
        return refused;
    }
    if (!game.updateAvailable) {
        return game.title + " is up to date";
    }
    InstallJob* job = nullptr;
    switch (game.source) {
    case library::Source::Steam:
        if (game.fromFumarole || (!steamReady_() && hasFumarole_)) {
            // fumarole runs it, or no Steam client does here: fumarole updates the build installed,
            // a Steam install's included, in its folder.
            fumarole_.setBuilds(game.builds, game.windowsInstall);
            fumarole_.setUpdate(game.windowsInstall);
            fumarole_.setFolder(game.installFolder.empty() ? std::nullopt
                                                           : std::optional{game.installFolder});
            job = &fumarole_;
            break;
        }
        if (!steamReady_()) {
            return "Steam is not running";
        }
        steamUpdate_.setVerify(false);
        job = &steamUpdate_;
        break;
    case library::Source::Epic:
        epic_.setUpdate(true);
        job = &epic_;
        break;
    case library::Source::Gog: {
        std::optional<library::gog::Installed> record;
        try {
            record = gogRecords_.find(game.sourceId);
        } catch (const std::runtime_error& error) {
            return error.what();
        }
        if (!record) {
            return OPENSU_DISPLAY_NAME " has no record of the GOG install";
        }
        gog_.setUpdate(std::move(record));
        job = &gog_;
        break;
    }
    case library::Source::Rom:
    case library::Source::Own:
    case library::Source::Remote:
        break;
    }
    if (job == nullptr || !begin(*job, game, Work::Update)) {
        return busy();
    }
    return {};
}

std::string Installs::verify(const library::Game& game) {
    if (std::string refused = refusal(game, Work::Verify); !refused.empty()) {
        return refused;
    }
    if (game.source != library::Source::Steam) {
        return "only Steam games are verified here";
    }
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
        return "Steam is not running";
    }
    if (!begin(*job, game, Work::Verify)) {
        return busy();
    }
    return {};
}

std::string Installs::busy() {
    if (!running()) {
        return {};
    }
    switch (lastWork_) {
    case Work::Install:
        break;
    case Work::Update:
        return title_ + " is still updating";
    case Work::Verify:
        return title_ + " is still being verified";
    case Work::Uninstall:
        return title_ + " is still uninstalling";
    }
    return title_ + " is still installing";
}

std::string Installs::refusal(const library::Game& game, Work work) {
    if (!supports(game.source)) {
        return work == Work::Uninstall ? OPENSU_DISPLAY_NAME " never deletes ROMs"
                                       : OPENSU_DISPLAY_NAME " does not update ROMs";
    }
    if (!game.installed) {
        return game.title + " is not installed";
    }
    if (playing_(game)) {
        return game.title + " is running";
    }
    return busy();
}

Removal Installs::removal(const library::Game& game) {
    if (std::string refused = refusal(game, Work::Uninstall); !refused.empty()) {
        return Removal{.refusal = std::move(refused)};
    }
    return uninstall_.removal(game, folders_(game.source));
}

std::string Installs::uninstall(const library::Game& game) {
    if (std::string refused = removal(game).refusal; !refused.empty()) {
        return refused;
    }
    uninstall_.setGame(game, folders_(game.source));
    if (!begin(uninstall_, game, Work::Uninstall)) {
        return busy();
    }
    return {};
}

std::optional<Installs::Status> Installs::status() const {
    if (last_ == nullptr) {
        return std::nullopt;
    }
    std::optional<InstallJob::Status> job = last_->status();
    if (!job) {
        return std::nullopt;
    }
    return Status{.store = lastStore_, .work = lastWork_, .job = std::move(*job)};
}

void Installs::cancel() {
    if (InstallJob* job = current()) {
        job->cancel();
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
    return uninstall_.running() ? &uninstall_ : nullptr;
}

bool Installs::running() {
    return current() != nullptr;
}

std::optional<InstallJob::Report> Installs::take() {
    InstallJob* job = current();
    return job != nullptr ? job->take() : std::nullopt;
}

void Installs::decide(bool accepted) {
    if (InstallJob* job = current()) {
        job->decide(accepted);
    }
}

} // namespace opensu::app
