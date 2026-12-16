#include "package_installer.hpp"

namespace opensu::update {

std::unique_ptr<PackageInstaller> systemPackageInstaller(const std::filesystem::path& /*executable*/,
                                                         const std::filesystem::path& /*program*/) {
    return nullptr;
}

void startStagedInstall(const std::filesystem::path& /*executable*/, char** /*argv*/) {
}

} // namespace opensu::update
