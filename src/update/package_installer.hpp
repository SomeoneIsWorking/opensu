// package_installer — the system's installer for openSU's own package: what a release asset this
// platform installs from is called, and handing a downloaded one over. Android's
// PackageInstaller alone so far; elsewhere there is none.
#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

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
    /// Hands `package` to the system, which asks the player to confirm and replaces openSU; empty
    /// when the system took it, else why not. Main loop only.
    [[nodiscard]] virtual std::string install(const std::filesystem::path& package) = 0;
    /// Why the install the system last took did not happen, once; nothing until it says.
    [[nodiscard]] virtual std::optional<std::string> takeFailure() = 0;
};

/// The system's installer, or null where openSU cannot update itself yet.
[[nodiscard]] std::unique_ptr<PackageInstaller> systemPackageInstaller();

} // namespace opensu::update
