#include <stdexcept>

#include "stage_capture.hpp"

namespace opensu::stream {

std::optional<gpu2d::ImportedYcbcr> keepStagePicture(const gpu2d::ImportedYcbcr& /*picture*/,
                                                     bool /*holdBuffer*/) {
    return std::nullopt;
}

bool readStagePicture(const gpu2d::ImportedYcbcr& /*picture*/,
                      const std::function<void(const CapturedFrame&)>& /*read*/) {
    return false;
}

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
