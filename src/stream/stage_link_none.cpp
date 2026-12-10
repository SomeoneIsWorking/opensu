#include <stdexcept>

#include "stage_capture.hpp"

namespace opensu::stream {

std::string StageLink::missing() {
    return "this system has no Gamescope stream to capture";
}

// NOLINTBEGIN(performance-unnecessary-value-param): the PipeWire backend moves `hand`
std::unique_ptr<StageLink> StageLink::open(const std::filesystem::path& /*gamescopeSocket*/,
                                           Hand /*hand*/) {
    throw std::runtime_error{missing()};
}
// NOLINTEND(performance-unnecessary-value-param)

} // namespace opensu::stream
