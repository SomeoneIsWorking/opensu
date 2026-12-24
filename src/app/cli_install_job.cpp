#include "cli_install_job.hpp"

#include <stdexcept>
#include <utility>

#include "launch/command.hpp"
#include "launch/launch_progress.hpp"
#include "library/game.hpp"
#include "lucent/log.h"

namespace opensu::app {

CliInstallJob::CliInstallJob(std::string program, std::string tool, std::string logTag)
    : program_{std::move(program)}, tool_{std::move(tool)}, logTag_{std::move(logTag)} {
}

std::optional<std::string> CliInstallJob::ended(const std::string&, bool) {
    return std::nullopt;
}

std::vector<std::string> CliInstallJob::environment(const std::stop_token&, const std::string&) {
    return {};
}

std::string CliInstallJob::from() const {
    return {};
}

void CliInstallJob::runTool(const std::vector<std::string>& arguments) const {
    const std::optional<launch::Captured> ran =
        launch::runCaptured(program_, arguments, launch::CaptureErrors::Merged);
    if (!ran || ran->status != 0) {
        lucent::warn(logTag_, "{} {} failed: {}", tool_, arguments.front(),
                     ran ? ran->output : "it is not installed");
    }
}

void CliInstallJob::removeDownloaded(const std::filesystem::path& folder) const {
    std::error_code error;
    if (!std::filesystem::is_directory(std::filesystem::symlink_status(folder, error))) {
        return;
    }
    std::filesystem::remove_all(folder, error);
    if (error) {
        lucent::warn(logTag_, "{} could not be deleted: {}", folder.string(), error.message());
    } else {
        lucent::info(logTag_, "{}: what was downloaded is deleted from {}", title(),
                     folder.string());
    }
}

void CliInstallJob::run(const std::stop_token& stop, const std::string& appId) {
    post(Report{.line = "Starting the download"});
    std::vector<std::string> args;
    std::vector<std::string> added;
    try {
        args = arguments(stop, appId);
        added = environment(stop, appId);
    } catch (const library::RequestStopped&) {
        return;
    } catch (const std::runtime_error& error) {
        post(Report{.finished = true, .failure = error.what()});
        return;
    }
    std::optional<std::string> failure;
    const std::optional<int> status = launch::runStreaming(
        program_, args,
        [this, &failure](std::string_view line) {
            if (const std::optional<library::InstallProgress> progress = progressIn(line)) {
                std::string text = launch::describe(
                    launch::LaunchProgress{.stage = launch::LaunchProgress::Stage::Installing,
                                           .fraction = progress->fraction});
                if (const std::string device = from(); !device.empty()) {
                    text += " · from " + device;
                }
                post(Report{.line = std::move(text),
                            .fraction = progress->fraction,
                            .transfer = progress->transfer});
            } else if (std::optional<std::string> reason = failureIn(line); reason && !failure) {
                failure = std::move(reason);
            }
        },
        stop, {}, added);
    const bool installed = status && *status == 0;
    std::optional<std::string> recordFailure;
    try {
        recordFailure = ended(appId, installed);
    } catch (const std::runtime_error& error) {
        recordFailure = error.what();
    }
    // A stop that comes once the game is in changes nothing.
    if (stop.stop_requested() && !installed) {
        return;
    }
    if (!status) {
        post(Report{.finished = true, .failure = tool_ + " is not installed"});
    } else if (*status != 0) {
        post(Report{.finished = true,
                    .failure = failure.value_or(tool_ + " stopped with status " +
                                                std::to_string(*status))});
    } else if (recordFailure) {
        post(Report{.finished = true, .failure = *recordFailure});
    } else {
        lucent::info(logTag_, "{} is installed", title());
        post(Report{.finished = true});
    }
}

} // namespace opensu::app
