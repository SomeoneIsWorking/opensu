// fumarole_install_job — one Steam install through fumarole, for a game it lists as owned: runs
// `fumarole install <appid> --os <os> --json` and shows the progress it prints. The build is this
// OS's own where fumarole installs it (macOS) unless the player picked Windows, else the Windows
// one, run under Wine (`fumaroleInstallOs`). A paired openSU that has the game gives what it can of
// it (`NearbyCopy`).
#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "cli_install_job.hpp"
#include "library/game.hpp"
#include "nearby_copy.hpp"

namespace opensu::app {

class FumaroleInstallJob final : public CliInstallJob {
  public:
    /// `program` is fumarole's executable; `nearby` looks for the game on a paired openSU, on the
    /// job's thread.
    explicit FumaroleInstallJob(std::string program, NearbyCopy::Finder nearby = {});
    ~FumaroleInstallJob();

    /// The game's own folder for the next run (`--path`), where any chunk already on disk is kept;
    /// none leaves it to `setInto`. Call before start(), while idle.
    void setFolder(std::optional<std::filesystem::path> folder) {
        folder_ = std::move(folder);
        into_.reset();
    }

    /// The folder the next install gets a folder in (`--into`): a Steam library, shared with the
    /// Steam client, or any other; none leaves fumarole's choice. Call before start(), while idle.
    void setInto(std::optional<std::filesystem::path> folder) {
        into_ = std::move(folder);
        folder_.reset();
    }

    /// The next install's game builds, and whether the player picked its Windows one. Call before
    /// start(), while idle.
    void setBuilds(const library::Game::Builds& builds, bool windowsPicked) {
        builds_ = builds;
        windowsPicked_ = windowsPicked;
        installedWindows_.reset();
    }

    /// The next run updates an install of the Windows build (`windows`) or this OS's own, in
    /// place: fumarole brings it to the current build, keeping what is already on disk. Call
    /// with `setFolder` before start(), while idle.
    void setUpdate(bool windows) {
        installedWindows_ = windows;
    }

  private:
    /// The build the next run installs or updates, as fumarole's `--os` names it.
    [[nodiscard]] std::string os() const;
    std::vector<std::string> arguments(const std::stop_token& stop,
                                       const std::string& appId) override;
    std::vector<std::string> environment(const std::stop_token& stop,
                                         const std::string& appId) override;
    [[nodiscard]] std::string from() const override;
    std::optional<std::string> ended(const std::string& appId, bool installed) override;
    std::optional<library::InstallProgress> progressIn(std::string_view line) override;
    std::optional<std::string> failureIn(std::string_view line) const override;
    void discard(const std::string& appId) override;

    NearbyCopy::Finder findNearby_;
    /// The running install's; the job's thread only.
    std::unique_ptr<NearbyCopy> nearby_;
    std::optional<std::filesystem::path> folder_;
    std::optional<std::filesystem::path> into_;
    library::Game::Builds builds_;
    bool windowsPicked_{false};
    /// For an update, the build installed: Windows or this OS's own.
    std::optional<bool> installedWindows_;
};

} // namespace opensu::app
