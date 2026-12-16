// package_installer — what puts openSU's own package in place on this platform: the release asset
// it installs from and handing a downloaded one over. Android's PackageInstaller, and on Linux a
// versioned install's next folder or the AppImage file itself; elsewhere there is none.
#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace opensu::update {

class PackageInstaller {
  public:
    PackageInstaller() = default;
    virtual ~PackageInstaller() = default;
    PackageInstaller(const PackageInstaller&) = delete;
    PackageInstaller& operator=(const PackageInstaller&) = delete;
    PackageInstaller(PackageInstaller&&) = delete;
    PackageInstaller& operator=(PackageInstaller&&) = delete;

    /// The release asset this platform installs, as an ECMAScript regular expression over its name.
    [[nodiscard]] virtual std::string assetPattern() const = 0;
    /// How the install replaces this build, for the Update row.
    [[nodiscard]] virtual std::string_view note() const = 0;
    /// What the Update row says while the installer has the package.
    [[nodiscard]] virtual std::string_view installing() const = 0;
    /// Starts putting `package`, release `version`, in place; empty when it started, else why
    /// not. Main loop only.
    [[nodiscard]] virtual std::string install(const std::filesystem::path& package,
                                              const std::string& version) = 0;
    /// Why the install last started did not happen, once; nothing until it says.
    [[nodiscard]] virtual std::optional<std::string> takeFailure() = 0;
    /// Whether the install last started has finished and takes effect at openSU's next start,
    /// once.
    [[nodiscard]] virtual bool takeInstalled() = 0;
};

/// The installer for this openSU, whose real executable is `executable` and which was started as
/// `program` (the AppImage file when it runs from one); null where it cannot update itself.
[[nodiscard]] std::unique_ptr<PackageInstaller>
systemPackageInstaller(const std::filesystem::path& executable,
                       const std::filesystem::path& program);

/// At start, before anything else runs: when an update was installed for this start, switches to
/// it and starts it in place of this process with the same `argv`; returns when there is none or
/// it cannot start, and this version runs on.
void startStagedInstall(const std::filesystem::path& executable, char** argv);

} // namespace opensu::update
