#include "epic_install_job.hpp"

#include <utility>

#include "library/epic.hpp"
#include "library/install_log.hpp"

namespace opensu::app {

EpicInstallJob::EpicInstallJob() : CliInstallJob{"legendary", "legendary", "epic"} {
}

EpicInstallJob::EpicInstallJob(std::string binary)
    : CliInstallJob{std::move(binary), "legendary", "epic"} {
}

EpicInstallJob::~EpicInstallJob() {
    halt();
}

std::vector<std::string> EpicInstallJob::arguments(const std::stop_token& /*stop*/,
                                                   const std::string& appName) {
    appName_ = appName;
    meter_ = {};
    if (import_) {
        // --skip-dlcs answers the DLC question, as its stdin is closed.
        return {"import",          "--skip-dlcs", "--platform",
                import_->platform, appName,       import_->folder.string()};
    }
    if (update_) {
        // An alias of install that refuses a game not installed (--update-only); legendary keeps
        // the install's folder, platform and chosen packs.
        return {"update", appName, "--update-only", "-y", "--skip-sdl"};
    }
    // -y answers legendary's prompts; --skip-sdl keeps it from asking which optional packs to
    // fetch, as its stdin is closed.
    std::vector<std::string> arguments{"install", appName, "-y", "--skip-sdl"};
    if (folder_) {
        arguments.insert(arguments.end(), {"--base-path", folder_->string()});
    }
    return arguments;
}

std::optional<library::InstallProgress> EpicInstallJob::progressIn(std::string_view line) {
    if (!update_ && !import_) {
        // Logged before the first byte is written: a folder there already is not this install's.
        if (std::filesystem::path folder = library::epic::installPath(line); !folder.empty()) {
            std::error_code error;
            if (!std::filesystem::exists(folder, error)) {
                partial_.insert_or_assign(appName_, folder);
            }
            namedFolder_ = std::move(folder);
        } else if (library::epic::resumesDownload(line)) {
            partial_.insert_or_assign(appName_, namedFolder_);
        }
    }
    return meter_.read(line);
}

void EpicInstallJob::discard(const std::string& appName) {
    if (update_ || import_) {
        return;
    }
    if (const auto folder = partial_.find(appName); folder != partial_.end()) {
        removeDownloaded(folder->second);
        partial_.erase(folder);
    }
}

std::optional<std::string> EpicInstallJob::failureIn(std::string_view line) const {
    return library::epic::installFailure(line);
}

} // namespace opensu::app
