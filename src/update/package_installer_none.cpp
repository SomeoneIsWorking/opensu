#include "package_installer.hpp"

namespace opensu::update {

std::unique_ptr<PackageInstaller> systemPackageInstaller() {
    return nullptr;
}

} // namespace opensu::update
