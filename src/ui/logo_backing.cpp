#include "logo_backing.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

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
/// A light theme's ground, and the share of a logo's edges that may be pale on it.
constexpr Colour lightGround{235, 228, 240, 255};
constexpr float palestEdges = 0.12f;
/// How far inside an edge its colour is read, clear of the smoothing.
constexpr int edgeInset = 2;
constexpr Colour glowInk{240, 240, 246, 255};
constexpr Colour shadeInk{34, 26, 40, 255};
/// How much the blurred shape is strengthened, so it is full at the logo's edge before it fades,
/// and the most of its ink it shows.
constexpr float spread = 3.0f;
constexpr float strongest = 0.85f;

/// The share of `logo`'s solid pixels that stand out on a dark ground; all of a clear one.
float seenOnDark(const gpu2d::image::Bitmap& logo) {
    float solid = 0.0f;
    float seen = 0.0f;
    for (std::size_t at = 0; at + 3 < logo.rgba.size(); at += 4) {
        if (logo.rgba[at + 3] < solidAlpha) {
            continue;
        }
        solid += 1.0f;
        const Colour pixel{logo.rgba[at], logo.rgba[at + 1], logo.rgba[at + 2], 255};
        if (theme::contrast(pixel, ground) >= seenContrast) {
            seen += 1.0f;
        }
    }
    return solid == 0.0f ? 1.0f : seen / solid;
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

std::uint8_t byteOf(float value) noexcept {
    return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0f, 255.0f)));
}

/// `line`'s `count` values, `step` apart, averaged over `radius` to each side.
void averageLine(std::span<float> line, std::size_t count, std::size_t step, std::size_t radius) {
    std::vector<float> own(count);
    for (std::size_t i = 0; i < count; ++i) {
        own[i] = line[i * step];
    }
    float sum = 0.0f;
    for (std::size_t i = 0; i < std::min(radius, count); ++i) {
        sum += own[i];
    }
    const auto window = static_cast<float>(radius * 2 + 1);
    for (std::size_t i = 0; i < count; ++i) {
        if (i + radius < count) {
            sum += own[i + radius];
        }
        if (i > radius) {
            sum -= own[i - radius - 1];
        }
        line[i * step] = sum / window;
    }
}

/// `logo`'s shape, 0 to 1, blurred to at most `margin` pixels past its edges.
std::vector<float> blurredShape(const gpu2d::image::Bitmap& logo, int margin) {
    const auto width = static_cast<std::size_t>(logo.width);
    const auto height = static_cast<std::size_t>(logo.height);
    std::vector<float> shape(width * height);
    for (std::size_t i = 0; i < shape.size(); ++i) {
        shape[i] = static_cast<float>(logo.rgba[i * 4 + 3]) / 255.0f;
    }
    const auto radius = static_cast<std::size_t>(margin / 2);
    constexpr int passes = 2;
    for (int pass = 0; pass < passes; ++pass) {
        for (std::size_t y = 0; y < height; ++y) {
            averageLine(std::span{shape}.subspan(y * width), width, 1, radius);
        }
        for (std::size_t x = 0; x < width; ++x) {
            averageLine(std::span{shape}.subspan(x), height, width, radius);
        }
    }
    return shape;
}

gpu2d::image::Bitmap framed(const gpu2d::image::Bitmap& logo, int margin) {
    gpu2d::image::Bitmap out{
        .width = logo.width + margin * 2, .height = logo.height + margin * 2, .rgba = {}};
    out.rgba.resize(static_cast<std::size_t>(out.width) * static_cast<std::size_t>(out.height) * 4);
    for (int y = 0; y < logo.height; ++y) {
        const auto row = logo.rgba.begin() + static_cast<std::ptrdiff_t>(logo.offset(0, y));
        std::copy_n(row, static_cast<std::ptrdiff_t>(logo.width) * 4,
                    out.rgba.begin() + static_cast<std::ptrdiff_t>(out.offset(margin, y + margin)));
    }
    return out;
}

/// Puts `ink` behind `logo` where its shape spreads to.
void back(gpu2d::image::Bitmap& logo, Colour ink, int margin) {
    const std::vector<float> shape = blurredShape(logo, margin);
    const std::array inks{static_cast<float>(ink.r), static_cast<float>(ink.g),
                          static_cast<float>(ink.b)};
    for (std::size_t i = 0; i < shape.size(); ++i) {
        const std::size_t at = i * 4;
        const float own = static_cast<float>(logo.rgba[at + 3]) / 255.0f;
        const float behind = std::min(shape[i] * spread, 1.0f) * strongest * (1.0f - own);
        const float alpha = own + behind;
        if (behind <= 0.0f) {
            continue;
        }
        for (std::size_t channel = 0; channel < inks.size(); ++channel) {
            logo.rgba[at + channel] = byteOf(
                (static_cast<float>(logo.rgba[at + channel]) * own + inks[channel] * behind) /
                alpha);
        }
        logo.rgba[at + 3] = byteOf(alpha * 255.0f);
    }
}

} // namespace

gpu2d::image::Bitmap logoOnBacking(const gpu2d::image::Bitmap& logo, bool light, int margin) {
    gpu2d::image::Bitmap out = framed(logo, margin);
    if (light && paleEdges(logo) >= palestEdges) {
        back(out, shadeInk, margin);
    } else if (!light && seenOnDark(logo) < leastSeen) {
        back(out, glowInk, margin);
    }
    return out;
}

} // namespace opensu::ui
