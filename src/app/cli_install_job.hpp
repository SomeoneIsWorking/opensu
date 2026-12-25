// cli_install_job — an install done by a store's downloader program (legendary, gogdl): run it,
// turn the progress it logs into reports, and say why it failed. A store's job supplies the
// command line and reads the downloader's output.
#pragma once

#include <filesystem>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "install_job.hpp"

namespace opensu::app {

class CliInstallJob : public InstallJob {
  protected:
    /// `program` is the downloader's executable; `tool` its name in messages to the player;
    /// `logTag` names the store in the log.
    CliInstallJob(std::string program, std::string tool, std::string logTag);
    ~CliInstallJob() = default;

    /// The downloader's arguments for installing `appId`. Runs on the job's thread before the
    /// program starts; a std::runtime_error fails the install with its message, and a
    /// library::RequestStopped of a request `stop` ended drops it.
    virtual std::vector<std::string> arguments(const std::stop_token& stop,
                                               const std::string& appId) = 0;

    /// What the downloader's environment gets, each a "NAME=value". Runs on the job's thread after
    /// `arguments`; what it names must last until `ended`.
    virtual std::vector<std::string> environment(const std::stop_token& stop,
                                                 const std::string& appId);

    /// The paired openSU the files come from; empty when that is the store.
    [[nodiscard]] virtual std::string from() const;

    /// How far the install is, from one line of the downloader's output.
    virtual std::optional<library::InstallProgress> progressIn(std::string_view line) = 0;

    /// Why the install failed, from one line of the downloader's output.
    virtual std::optional<std::string> failureIn(std::string_view line) const = 0;

    /// Reports how far the install is.
    void postProgress(const library::InstallProgress& progress);

    /// Runs the downloader with `arguments` to its end, logging why when it fails.
    void runTool(const std::vector<std::string>& arguments) const;
    /// Deletes the folder a stopped install was filling; a symlink is left alone.
    void removeDownloaded(const std::filesystem::path& folder) const;

    /// Called once the program is over, or was stopped, with whether it installed the game; a
    /// store takes its own records here. A returned text fails the install.
    virtual std::optional<std::string> ended(const std::string& appId, bool installed);

    void run(const std::stop_token& stop, const std::string& appId) override;

  private:
    std::string program_;
    std::string tool_;
    std::string logTag_;
};

} // namespace opensu::app
