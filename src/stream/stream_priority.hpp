// stream_priority — what a remote game's stream gives up first when the link cannot carry it all,
// as the guest's player picked it. Fluidity keeps every frame: the bit rate and then the picture's
// size give way, and the guest never asks for fewer frames. Quality keeps the picture: while the
// bit rate cannot give the whole picture `qualityBitsPerPixel` at every frame the host sends fewer
// frames, each with the whole rate (`qualityRate`), and only at the fewest does the picture shrink.
// Balanced is in between: the guest asks for fewer frames when it falls behind, each frame keeping
// its share of the rate, and the picture shrinks once the rate is thin at every frame.
#pragma once

#include <array>
#include <cstdint>

namespace opensu::stream {

enum class StreamPriority : std::uint8_t { Balanced = 0, Quality = 1, Fluidity = 2 };

/// The priority a byte off the wire names; Balanced for any other.
[[nodiscard]] constexpr StreamPriority priorityOf(std::uint8_t value) noexcept {
    return value == static_cast<std::uint8_t>(StreamPriority::Quality) ? StreamPriority::Quality
           : value == static_cast<std::uint8_t>(StreamPriority::Fluidity)
               ? StreamPriority::Fluidity
               : StreamPriority::Balanced;
}

/// How many times a codec's least bits a pixel Quality keeps before it gives a frame up.
inline constexpr double qualityBitsMargin = 2.0;

/// The frame rates Quality steps through, most first; 0 is every frame the host captures, which
/// `fullRate` counts as.
inline constexpr std::array<std::uint8_t, 3> qualityRateSteps{0, 45, 30};

/// The frames a second Quality sends: the most of `qualityRateSteps` at which `codedBitsPerSecond`
/// gives a picture of `pixels` `leastBitsPerPixel` times `qualityBitsMargin`, else the fewest.
[[nodiscard]] constexpr std::uint8_t qualityRate(double codedBitsPerSecond, double pixels,
                                                 double leastBitsPerPixel, int fullRate) noexcept {
    for (const std::uint8_t rate : qualityRateSteps) {
        const double perSecond = rate == 0 ? fullRate : rate;
        if (codedBitsPerSecond / (pixels * perSecond) >= leastBitsPerPixel * qualityBitsMargin) {
            return rate;
        }
    }
    return qualityRateSteps.back();
}

} // namespace opensu::stream
