#include "fumarole_install_job.hpp"

#include "library/fumarole_installs.hpp"
#include "library/store_builds.hpp"

namespace opensu::app {

FumaroleInstallJob::FumaroleInstallJob(std::string program)
    : CliInstallJob{std::move(program), "fumarole", "fumarole"} {
}

FumaroleInstallJob::~FumaroleInstallJob() {
    halt();
}

std::string FumaroleInstallJob::os() const {
    return std::string{installedWindows_ ? (*installedWindows_ ? std::string_view{"windows"}
                                                               : library::fumaroleHostOs)
                                         : library::fumaroleInstallOs(builds_, windowsPicked_)};
}

std::vector<std::string> FumaroleInstallJob::arguments(const std::stop_token& /*stop*/,
                                                       const std::string& appId) {
    std::vector<std::string> arguments{"install", appId, "--os", os(), "--json"};
    if (folder_) {
        arguments.insert(arguments.end(), {"--path", folder_->string()});
    } else if (into_) {
        arguments.insert(arguments.end(), {"--into", into_->string()});
    }
    return arguments;
}

std::optional<library::InstallProgress> FumaroleInstallJob::progressIn(std::string_view line) {
    return library::fumarole::installProgress(line);
}

void FumaroleInstallJob::discard(const std::string& appId) {
    if (!installedWindows_) {
        runTool({"uninstall", appId, "--os", os()});
    }
}

std::optional<std::string> FumaroleInstallJob::failureIn(std::string_view line) const {
    return library::fumarole::installFailure(line);
}

} // namespace opensu::app
