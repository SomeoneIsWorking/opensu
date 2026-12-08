#include <stdexcept>

#include "stage_capture.hpp"

namespace paintedwall::stream {

std::string StageLink::missing() {
    return "this system has no Gamescope stream to capture";
}

// NOLINTNEXTLINE(performance-unnecessary-value-param): the PipeWire backend moves it
std::unique_ptr<StageLink> StageLink::open(const std::filesystem::path& /*gamescopeSocket*/,
                                           Hand /*hand*/) {
    throw std::runtime_error{missing()};
}

} // namespace paintedwall::stream
