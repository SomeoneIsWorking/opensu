#include "battery.hpp"

namespace opensu::device {

bool chargerConnected(const std::filesystem::path& /*root*/) {
    return false;
}

} // namespace opensu::device
