// self_update — openSU's own update: the latest release read against the running version, its
// package for this platform downloaded into the cache and checked against the SHA-256 the release
// publishes, and handed to the platform's installer once the player presses Update. The check and
// the download run on a worker; the installer is called from the main loop.
#pragma once

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>

#include "library/emulator_release.hpp"
#include "net/web_client.hpp"
#include "package_installer.hpp"

namespace opensu::update {

/// openSU's latest release as GitHub's release JSON.
inline constexpr std::string_view releaseApi =
    "https://api.github.com/repos/SomeoneIsWorking/opensu/releases/latest";
/// Where every release package is downloaded from.
inline constexpr std::string_view releaseDownloads =
    "https://github.com/SomeoneIsWorking/opensu/releases/download/";

class SelfUpdate {
  public:
    enum class Step : std::uint8_t {
        /// No check has run yet.
        Unchecked,
        Checking,
        /// The running version is the newest.
        Current,
        /// A newer release is there to download.
        Available,
        Downloading,
        /// The installer has the package: the system asks the player, or it is put in place.
        Installing,
        /// The newer release is in place and runs from openSU's next start.
        Installed,
        /// The last check, download or install failed; `error` says why.
        Failed,
    };

    struct Status {
        Step step{Step::Unchecked};
        /// The newest release's version, once a check found it.
        std::string newest;
        /// How much of the download has arrived, from 0 to 1.
        double fraction{0.0};
        std::string error;
        /// Whether Update has something to do: a newer release or its package is there.
        bool updatable{false};
    };

    /// `running` is this build's version; `api` the release JSON to read, empty for openSU's own
    /// (`releaseApi`); downloads go under `<cacheDir>/update`.
    SelfUpdate(PackageInstaller& installer, std::string running,
               const std::filesystem::path& cacheDir, const std::string& api);
    ~SelfUpdate();
    SelfUpdate(const SelfUpdate&) = delete;
    SelfUpdate& operator=(const SelfUpdate&) = delete;
    SelfUpdate(SelfUpdate&&) = delete;
    SelfUpdate& operator=(SelfUpdate&&) = delete;

    /// Reads the latest release, unless a check, download or install runs or one was installed.
    void check();
    /// Downloads the newer release, or hands the package already downloaded to the installer at
    /// the next `service`. Nothing unless `Status::updatable`.
    void update();
    /// Takes the worker's and the installer's news; hands a finished download to the installer.
    /// Whether the status changed. Main loop only.
    bool service();

    [[nodiscard]] Status status() const;
    [[nodiscard]] const std::string& running() const noexcept {
        return running_;
    }
    [[nodiscard]] const PackageInstaller& installer() const noexcept {
        return installer_;
    }

  private:
    void runCheck(const std::stop_token& stop);
    void runDownload(const std::stop_token& stop, const library::roms::ReleaseAsset& asset);
    /// Sets the status under the lock and marks it changed.
    void set(Status status);
    [[nodiscard]] bool busy() const;

    net::WebClient web_;
    PackageInstaller& installer_;
    std::string running_;
    std::filesystem::path dir_;
    library::roms::ReleaseSource source_;
    library::roms::EmulatorRelease release_;

    mutable std::mutex mutex_;
    Status status_;
    /// The newer release's package, once a check found one.
    std::optional<library::roms::ReleaseAsset> asset_;
    /// The verified download, once there is one.
    std::optional<std::filesystem::path> package_;
    /// The package waits for `service` to hand it to the installer.
    bool handOver_{false};
    bool changed_{false};
    std::jthread worker_;
};

} // namespace opensu::update
