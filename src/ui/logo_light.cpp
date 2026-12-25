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

/// A light theme's ground, and the share of a logo's edges that may be pale on it.
constexpr Colour lightGround{235, 228, 240, 255};
constexpr float palestEdges = 0.12f;
/// How far inside an edge its colour is read, clear of the smoothing.
constexpr int edgeInset = 2;
constexpr Colour shadeInk{34, 26, 40, 255};
/// From this contrast up a pixel stays, and at none it is all ink.
constexpr float staysFrom = 3.0f;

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

/// The share of the edges along the rows, where the logo meets the ground, that a light ground
/// would swallow.
float paleEdges(const gpu2d::image::Bitmap& logo) {
    const auto solid = [&logo](int x, int y) {
        return x >= 0 && x < logo.width && logo.rgba[logo.offset(x, y) + 3] >= solidAlpha;
    };
    float edges = 0.0f;
    float pale = 0.0f;
    for (int y = 0; y < logo.height; ++y) {
        for (int x = 0; x < logo.width; ++x) {
            for (const int side : {-1, 1}) {
                const int inside = x - side * edgeInset;
                if (!solid(x, y) || solid(x + side, y) || !solid(inside, y)) {
                    continue;
                }
                const std::size_t at = logo.offset(inside, y);
                const Colour own{logo.rgba[at], logo.rgba[at + 1], logo.rgba[at + 2], 255};
                edges += 1.0f;
                if (theme::contrast(own, lightGround) < seenContrast) {
                    pale += 1.0f;
                }
            }
        }
    }
    return edges == 0.0f ? 0.0f : pale / edges;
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

gpu2d::image::Bitmap shadedForLight(gpu2d::image::Bitmap logo) {
    if (paleEdges(logo) < palestEdges) {
        return logo;
    }
    for (std::size_t at = 0; at + 3 < logo.rgba.size(); at += 4) {
        const Colour own{logo.rgba[at], logo.rgba[at + 1], logo.rgba[at + 2], 255};
        const float seen = (theme::contrast(own, lightGround) - 1.0f) / (staysFrom - 1.0f);
        const Colour shaded = theme::mixed(shadeInk, own, std::clamp(seen, 0.0f, 1.0f));
        logo.rgba[at] = shaded.r;
        logo.rgba[at + 1] = shaded.g;
        logo.rgba[at + 2] = shaded.b;
    }
    return logo;
}

} // namespace opensu::ui
