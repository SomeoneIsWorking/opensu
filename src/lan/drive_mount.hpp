// drive_mount — an `InstallDrive` as a folder programs here can open, for as long as it lives
// (`docs/plans/lan-game-drive.md`). Linux mounts it through FUSE, without root (`fusermount3`);
// other systems say why not.
#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "install_drive.hpp"
#include "wire.hpp"

namespace opensu::lan {

class DriveMount {
  public:
    /// Whether this build can mount one at all.
    [[nodiscard]] static bool built() noexcept;
    /// Shows `files` at the empty folder `at`, made when it is not there, one left mounted by an
    /// openSU that ended without unmounting let go first; `helper` is the system's `fusermount3`,
    /// empty when it has none. Nothing, with `why`, when it cannot.
    [[nodiscard]] static std::unique_ptr<DriveMount>
    open(const std::vector<wire::RomFile>& files, const InstallDrive::Setup& setup,
         const std::filesystem::path& at, const std::filesystem::path& helper, std::string& why);

    DriveMount() = default;
    /// Unmounts it; a program still reading from it gets errors.
    virtual ~DriveMount() = default;
    DriveMount(const DriveMount&) = delete;
    DriveMount& operator=(const DriveMount&) = delete;
    DriveMount(DriveMount&&) = delete;
    DriveMount& operator=(DriveMount&&) = delete;

    [[nodiscard]] virtual InstallDrive::Tally tally() const = 0;
};

} // namespace opensu::lan
