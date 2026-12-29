#include "uninstall_job.hpp"

#include <chrono>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <utility>

#include "launch/command.hpp"
#include "library/fumarole_installs.hpp"
#include "library/install_log.hpp"
#include "library/store_builds.hpp"
#include "lucent/log.h"

namespace opensu::app {
namespace {

namespace fs = std::filesystem;

constexpr auto pollInterval = std::chrono::seconds{1};
/// How long Steam may take to delete the app's manifest once asked.
constexpr auto steamLimit = std::chrono::minutes{2};

/// The finished report's line, which the toast follows the title with.

} // namespace

UninstallJob::UninstallJob(steam::Client& steam, std::string legendary, std::string fumarole,
                           const fs::path& dataDir)
    : steam_{steam}, legendary_{std::move(legendary)}, fumarole_{std::move(fumarole)},
      paths_{library::gog::Paths::under(dataDir)}, records_{paths_.records} {
}

UninstallJob::~UninstallJob() {
    halt();
}

Removal UninstallJob::removal(const library::Game& game,
                              const std::optional<fs::path>& folder) const {
    if (game.source == library::Source::Steam) {
        if (game.fromFumarole) {
            return Removal{.what = "fumarole deletes the copy it installed"};
        }
        if (steam_.state() != launch::SteamState::Ready) {
            return Removal{.refusal = "Steam is not running"};
        }
        return Removal{.what = "Steam uninstalls the Steam copy"};
    }
    if (game.source == library::Source::Epic) {
        return Removal{.what = "legendary deletes the Epic copy"};
    }
    if (game.source == library::Source::Gog) {
        std::optional<library::gog::Installed> record;
        try {
            record = records_.of(game);
        } catch (const std::runtime_error& error) {
            return Removal{.refusal = error.what()};
        }
        if (!record) {
            return Removal{.refusal = OPENSU_DISPLAY_NAME " has no record of the GOG install"};
        }
        if (owned(*record, game.sourceId, folder)) {
            return Removal{.what = "deletes the GOG copy at " + record->path.string()};
        }
        return Removal{.what = "forgets the GOG copy and keeps " + record->path.string()};
    }
    if (game.source == library::Source::Own) {
        return Removal{.refusal =
                           OPENSU_DISPLAY_NAME " never deletes your own games. Remove from library "
                                               "forgets one."};
    }
    if (game.source == library::Source::Remote) {
        return Removal{.refusal = "A game on another " OPENSU_DISPLAY_NAME " is removed there."};
    }
    return Removal{.refusal = OPENSU_DISPLAY_NAME " never deletes ROMs"};
}

void UninstallJob::run(const std::stop_token& stop, const std::string& appId) {
    if (fromFumarole_) {
        uninstallFumarole(stop, appId);
    } else if (store_ == library::Source::Steam) {
        uninstallSteam(stop, appId);
    } else if (store_ == library::Source::Epic) {
        uninstallEpic(stop, appId);
    } else if (store_ == library::Source::Gog) {
        uninstallGog(appId);
    } else {
        post(Report{.finished = true,
                    .failure = OPENSU_DISPLAY_NAME " doesn't uninstall games from " +
                               std::string{library::label(store_)}});
    }
}

void UninstallJob::uninstallSteam(const std::stop_token& stop, const std::string& appId) {
    if (steam_.state() != launch::SteamState::Ready) {
        post(Report{.finished = true, .failure = "Steam is not running"});
        return;
    }
    post(Report{.line = "Steam is removing it"});
    if (std::string refused = steam_.uninstaller().uninstall(appId); !refused.empty()) {
        post(Report{.finished = true, .failure = std::move(refused)});
        return;
    }
    const auto deadline = std::chrono::steady_clock::now() + steamLimit;
    while (!stop.stop_requested()) {
        if (!steam_.hasManifest(appId)) {
            lucent::info("steam", "{} is uninstalled", title());
            post(Report{.line = title() + " is uninstalled.", .finished = true});
            return;
        }
        if (std::chrono::steady_clock::now() > deadline) {
            post(Report{.finished = true, .failure = "Steam did not remove it"});
            return;
        }
        std::this_thread::sleep_for(pollInterval);
    }
}

void UninstallJob::uninstallFumarole(const std::stop_token& stop, const std::string& appId) {
    post(Report{.line = "fumarole is removing it"});
    std::optional<std::string> failure;
    std::vector<std::string> arguments{"uninstall", appId};
    if (build_) {
        // Without it fumarole removes every build.
        arguments.insert(arguments.end(), {"--os", *build_ == library::StoreBuild::Windows
                                                       ? std::string{"windows"}
                                                       : std::string{library::fumaroleHostOs}});
    }
    const std::optional<int> status = launch::runStreaming(
        fumarole_, arguments,
        [&failure](std::string_view line) {
            if (std::optional<std::string> reason = library::fumarole::installFailure(line);
                reason && !failure) {
                failure = std::move(reason);
            }
        },
        stop);
    if (stop.stop_requested()) {
        return;
    }
    if (!status) {
        post(Report{.finished = true, .failure = "fumarole is not installed"});
    } else if (*status != 0) {
        post(Report{.finished = true,
                    .failure = failure.value_or("fumarole stopped with status " +
                                                std::to_string(*status))});
    } else {
        lucent::info("fumarole", "{} is uninstalled", title());
        post(Report{.line = title() + " is uninstalled.", .finished = true});
    }
}

void UninstallJob::uninstallEpic(const std::stop_token& stop, const std::string& appName) {
    post(Report{.line = "legendary is removing it"});
    std::optional<std::string> failure;
    // -y answers legendary's confirm, as its stdin is closed.
    const std::optional<int> status = launch::runStreaming(
        legendary_, {"uninstall", appName, "-y"},
        [&failure](std::string_view line) {
            if (std::optional<std::string> reason = library::install_log::loggedError(line);
                reason && !failure) {
                failure = std::move(reason);
            }
        },
        stop);
    if (stop.stop_requested()) {
        return;
    }
    if (!status) {
        post(Report{.finished = true, .failure = "legendary is not installed"});
    } else if (*status != 0) {
        post(Report{.finished = true,
                    .failure = failure.value_or("legendary stopped with status " +
                                                std::to_string(*status))});
    } else {
        lucent::info("epic", "{} is uninstalled", title());
        post(Report{.line = title() + " is uninstalled.", .finished = true});
    }
}

std::optional<fs::path> UninstallJob::owned(const library::gog::Installed& record,
                                            const std::string& id,
                                            const std::optional<fs::path>& folder) const {
    std::optional<fs::path> found = library::gog::ownedFolder(record, paths_.gameRoot(folder, id));
    return found ? found
                 : library::gog::ownedFolder(record, paths_.buildRoot(folder, id, record.platform));
}

void UninstallJob::uninstallGog(const std::string& gameId) {
    try {
        const std::string_view platform = !build_ ? std::string_view{}
                                          : *build_ == library::StoreBuild::Windows
                                              ? std::string_view{"windows"}
                                              : library::gogOwnPlatform;
        const std::optional<library::gog::Installed> record = records_.find(gameId, platform);
        if (!record) {
            post(Report{.finished = true,
                        .failure = OPENSU_DISPLAY_NAME " has no record of the GOG install"});
            return;
        }
        post(Report{.line = "Removing its files"});
        std::string line = title() + " is uninstalled.";
        if (const std::optional<fs::path> made = owned(*record, gameId, folder_)) {
            std::error_code ec;
            fs::remove_all(*made, ec);
            if (ec) {
                post(Report{.finished = true,
                            .failure = "cannot delete " + made->string() + ": " + ec.message()});
                return;
            }
            // The game's root, once gogdl's folder was all it held.
            fs::remove(made->parent_path(), ec);
        } else {
            line =
                title() + " is forgotten, and its files in " + record->path.string() + " are kept.";
        }
        records_.remove(gameId, record->platform);
        if (record->platform == "windows") {
            std::error_code unlisted;
            fs::remove(paths_.fileList(gameId), unlisted);
        }
        lucent::info("gog", "{}", line);
        post(Report{.line = std::move(line), .finished = true});
    } catch (const std::runtime_error& error) {
        post(Report{.finished = true, .failure = error.what()});
    }
}

} // namespace opensu::app
