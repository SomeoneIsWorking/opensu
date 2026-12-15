#include "panel.hpp"

namespace opensu::display {

Panel connectedPanel() {
    return Panel{};
}

std::optional<DrmScreen> shownScreen() {
    return std::nullopt;
}

} // namespace opensu::display
