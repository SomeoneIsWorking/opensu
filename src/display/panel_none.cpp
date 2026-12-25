#include "panel.hpp"

namespace opensu::display {

std::optional<DrmScreen> shownScreen() {
    return std::nullopt;
}

std::optional<DrmScreen> shownScreenOf(const std::filesystem::path& /*drm*/) {
    return std::nullopt;
}

} // namespace opensu::display
