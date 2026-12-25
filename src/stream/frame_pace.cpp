#include "frame_pace.hpp"

namespace opensu::stream {
namespace {

constexpr std::uint64_t microsPerSecond = 1'000'000;
/// The schedule takes a quarter of how far a sent capture was off it: more follows the captures'
/// jitter, less lets a drift reach half a capture.
constexpr std::int64_t followShare = 4;

} // namespace

bool FramePace::due(std::uint64_t capturedUs, std::uint8_t framesPerSecond,
                    int capturedPerSecond) const noexcept {
    if (framesPerSecond == 0 || dueUs_ == 0 || capturedPerSecond <= 0) {
        return true;
    }
    // Half a capture early still meets it, so a capture a little early is not put off a whole one.
    const std::uint64_t halfCaptureUs =
        microsPerSecond / (std::uint64_t{2} * static_cast<std::uint64_t>(capturedPerSecond));
    return capturedUs + halfCaptureUs >= dueUs_;
}

void FramePace::sent(std::uint64_t capturedUs, std::uint8_t framesPerSecond) noexcept {
    if (framesPerSecond == 0) {
        dueUs_ = 0;
        return;
    }
    const std::uint64_t periodUs = microsPerSecond / framesPerSecond;
    // A schedule a whole frame behind (a new rate, a stall in capture) starts again from here.
    if (dueUs_ == 0 || capturedUs >= dueUs_ + periodUs) {
        dueUs_ = capturedUs + periodUs;
        return;
    }
    // Moved toward the capture sent: a game at 59.94 a second drifts against an exact 30, and with
    // a capture due half way between two their jitter picks one or the other by turns.
    const std::int64_t offUs =
        static_cast<std::int64_t>(capturedUs) - static_cast<std::int64_t>(dueUs_);
    dueUs_ += periodUs + static_cast<std::uint64_t>(offUs / followShare);
}

} // namespace opensu::stream
