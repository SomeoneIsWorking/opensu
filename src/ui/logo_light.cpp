#include "logo_light.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "theme/contrast.hpp"

namespace opensu::ui {
namespace {

using theme::Colour;

/// The art under the shade its words stand on.
constexpr Colour ground{40, 40, 40, 255};
constexpr std::uint8_t solidAlpha = 128;
/// A pixel stands out from this contrast. Of 350 logos the 15 with a smaller share of such pixels
/// were the ones that could not be read.
constexpr float seenContrast = 2.0f;
constexpr float leastSeen = 0.1f;
/// How light a brightened logo's strongest channel is on average, and the least contrast it keeps.
constexpr float brightened = 235.0f;
constexpr float brightContrast = 3.0f;
/// A strongest channel under this has no colour worth keeping.
constexpr float colourless = 30.0f;
constexpr float nearWhite = 0.9f;

struct Reading {
    float seen{};
    std::array<float, 3> average{};
};

Reading readingOf(const gpu2d::image::Bitmap& logo) {
    Reading out;
    float solid = 0.0f;
    for (std::size_t at = 0; at + 3 < logo.rgba.size(); at += 4) {
        if (logo.rgba[at + 3] < solidAlpha) {
            continue;
        }
        solid += 1.0f;
        const Colour pixel{logo.rgba[at], logo.rgba[at + 1], logo.rgba[at + 2], 255};
        if (theme::contrast(pixel, ground) >= seenContrast) {
            out.seen += 1.0f;
        }
        for (std::size_t i = 0; i < out.average.size(); ++i) {
            out.average[i] += static_cast<float>(logo.rgba[at + i]);
        }
    }
    if (solid == 0.0f) {
        return Reading{.seen = 1.0f, .average = {}};
    }
    out.seen /= solid;
    for (float& channel : out.average) {
        channel /= solid;
    }
    return out;
}

std::uint8_t channelOf(float value) noexcept {
    return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0f, 255.0f)));
}

} // namespace

gpu2d::image::Bitmap litForDark(gpu2d::image::Bitmap logo) {
    const Reading reading = readingOf(logo);
    if (reading.seen >= leastSeen) {
        return logo;
    }
    const float high = std::ranges::max(reading.average);
    const float gain = high < colourless ? 1.0f : brightened / high;
    const Colour average{channelOf(reading.average[0] * gain), channelOf(reading.average[1] * gain),
                         channelOf(reading.average[2] * gain), 255};
    float white = high < colourless ? nearWhite : 0.0f;
    constexpr float step = 0.02f;
    while (white < nearWhite &&
           theme::contrast(theme::mixed(average, Colour{255, 255, 255, 255}, white), ground) <
               brightContrast) {
        white += step;
    }
    for (std::size_t at = 0; at + 3 < logo.rgba.size(); at += 4) {
        for (std::size_t i = 0; i < 3; ++i) {
            const float own = std::min(static_cast<float>(logo.rgba[at + i]) * gain, 255.0f);
            logo.rgba[at + i] = channelOf(std::lerp(own, 255.0f, white));
        }
    }
    return logo;
}

} // namespace opensu::ui
