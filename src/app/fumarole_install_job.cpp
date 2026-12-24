#include "fumarole_install_job.hpp"

#include "library/fumarole_installs.hpp"
#include "library/store_builds.hpp"
#include "lucent/log.h"

namespace opensu::app {

FumaroleInstallJob::FumaroleInstallJob(std::string program, NearbyCopy::Finder nearby)
    : CliInstallJob{std::move(program), "fumarole", "fumarole"}, findNearby_{std::move(nearby)} {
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

std::vector<std::string> FumaroleInstallJob::environment(const std::stop_token& stop,
                                                         const std::string& appId) {
    nearby_ = findNearby_ ? findNearby_(stop, appId, os()) : nullptr;
    const std::string address = nearby_ ? nearby_->address() : std::string{};
    return address.empty() ? std::vector<std::string>{}
                           : std::vector<std::string>{"FUMAROLE_NEARBY=" + address};
}

std::string FumaroleInstallJob::from() const {
    return nearby_ && nearby_->served() > 0 ? nearby_->device() : std::string{};
}

std::optional<std::string> FumaroleInstallJob::ended(const std::string& appId, bool installed) {
    if (nearby_) {
        lucent::info("fumarole", "{}: {} bytes came from {}{}", appId, nearby_->served(),
                     nearby_->device(), installed ? "" : ", not installed");
        nearby_.reset();
    }
    return std::nullopt;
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
