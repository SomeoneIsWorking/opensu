#include "drive_mount.hpp"

namespace opensu::lan {

bool DriveMount::built() noexcept {
    return false;
}

std::unique_ptr<DriveMount> DriveMount::open(const std::vector<wire::RomFile>& /*files*/,
                                             const InstallDrive::Setup& /*setup*/,
                                             const std::filesystem::path& /*at*/,
                                             const std::filesystem::path& /*helper*/,
                                             std::string& why) {
    why = "this system cannot mount it";
    return nullptr;
}

} // namespace opensu::lan
