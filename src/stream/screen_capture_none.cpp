#include <stdexcept>

#include "screen_capture.hpp"

namespace paintedwall::stream {

class ScreenCapture::Stream {};

std::string ScreenCapture::missing() {
    return "this system has no Gamescope stream to capture";
}

// NOLINTNEXTLINE(performance-unnecessary-value-param): the PipeWire backend moves it
ScreenCapture::ScreenCapture(Setup /*setup*/) {
    throw std::runtime_error{missing()};
}

ScreenCapture::~ScreenCapture() = default;

void ScreenCapture::fit(PictureSize /*size*/) {
}

} // namespace paintedwall::stream
