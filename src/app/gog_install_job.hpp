// gog_install_job — one GOG install or update: a Windows build through openSU's own downloader
// (`gog::ContentDownload`), a Linux one, which GOG offers only as an installer, through `gogdl
// download`, or `gogdl update` over a recorded install, with the progress it logs.
//
// gogdl's sign-in: openSU's TokenStore is the one saved token. Before the download the token
// is refreshed through `gog::Auth` (openSU's own refresh) and handed to gogdl in a transient
// owner-only file; whatever gogdl refreshed meanwhile is saved back and the file deleted. The
// download takes the Linux build when the library listing says GOG has one, else the Windows
// build, else the install fails. An update keeps the recorded folder and platform; gogdl appends
// its own folder name only for `download` (`gogdl/dl/managers/manager.py`). Either records the
// build gogdl left on disk.
#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "cli_install_job.hpp"
#include "library/game.hpp"
#include "library/gog_auth.hpp"
#include "library/gog_download.hpp"
#include "library/gog_installs.hpp"
#include "library/gogdl_auth.hpp"
#include "library/install_log.hpp"
#include "net/web_client.hpp"

namespace opensu::app {

class GogInstallJob final : public CliInstallJob {
  public:
    struct Options {
        /// openSU's data directory, where the token, the install records and the games are.
        std::filesystem::path dataDir;
        /// The gogdl executable; the tests point it at a stub.
        std::string gogdl{"gogdl"};
        /// GOG's hosts, which the tests point at a local server.
        library::gog::Endpoints endpoints{};
    };

    explicit GogInstallJob(Options options);
    ~GogInstallJob();

    /// The builds GOG lists for the game about to be started, and whether the player picked its
    /// Windows build. Call before start(), while idle.
    void setBuilds(const library::Game::Builds& builds, bool windowsPicked) {
        builds_ = builds;
        windowsPicked_ = windowsPicked;
    }

    /// The folder the next install goes under, as `<folder>/<game id>/<gogdl's folder>`; none uses
    /// openSU's data directory. Call before start(), while idle.
    void setFolder(std::optional<std::filesystem::path> folder) {
        folder_ = std::move(folder);
    }

    /// The recorded install the next start updates; none installs. Call before start(), while idle.
    void setUpdate(std::optional<library::gog::Installed> installed) {
        updating_ = std::move(installed);
    }

  private:
    /// Where the build being installed of game `gameId` goes: the game's root, or one of the
    /// build's own where the game's other build is, or may come, in that one.
    [[nodiscard]] std::filesystem::path gameRoot(const std::string& gameId) const;
    void run(const std::stop_token& stop, const std::string& gameId) override;
    /// The platform of the build the job is on. Throws when GOG lists none.
    [[nodiscard]] std::string platform() const;
    std::vector<std::string> arguments(const std::stop_token& stop,
                                       const std::string& gameId) override;
    std::optional<library::InstallProgress> progressIn(std::string_view line) override;
    std::optional<std::string> failureIn(std::string_view line) const override;
    void discard(const std::string& gameId) override;
    std::optional<std::string> ended(const std::string& gameId, bool installed) override;

    library::gog::Paths paths_;
    library::gog::TokenStore store_;
    net::WebClient web_;
    library::gog::Auth auth_;
    library::gog::GogdlAuthFile authFile_;
    library::gog::InstallRecords records_;
    library::gog::ContentDownload content_;
    /// The token handed to gogdl, to tell whether it refreshed it. Job thread only.
    std::string handedRefreshToken_;
    /// The builds the listing gave for the install being started. Set while idle.
    library::Game::Builds builds_;
    bool windowsPicked_{false};
    /// The folder the install being started goes under. Set while idle.
    std::optional<std::filesystem::path> folder_;
    /// The install being updated. Set while idle.
    std::optional<library::gog::Installed> updating_;
    /// The platform being downloaded. Job thread only.
    std::string platform_;
    /// Job thread only.
    library::install_log::Meter meter_;
};

} // namespace opensu::app
