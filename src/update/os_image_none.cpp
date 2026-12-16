#include "os_image.hpp"

namespace opensu::update {

std::unique_ptr<OsImageTransport> systemOsImageTransport() {
    return nullptr;
}

} // namespace opensu::update
