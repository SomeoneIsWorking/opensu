#include "contrast.hpp"

#include <algorithm>
#include <cmath>

namespace opensu::theme {
namespace {

/// Under this luminance white stands out from a colour more than black does.
constexpr float darkBelow = 0.179f;
/// The steps `readable` tries towards black or white.
constexpr int shades = 50;

} // namespace

float luminance(Colour colour) noexcept {
    const auto linear = [](std::uint8_t channel) {
        const float c = static_cast<float>(channel) / 255.0f;
        return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
    };
    return 0.2126f * linear(colour.r) + 0.7152f * linear(colour.g) + 0.0722f * linear(colour.b);
}

float contrast(Colour a, Colour b) noexcept {
    const float one = luminance(a) + 0.05f;
    const float other = luminance(b) + 0.05f;
    return std::max(one, other) / std::min(one, other);
}

Colour mixed(Colour from, Colour to, float t) noexcept {
    const auto channel = [t](std::uint8_t a, std::uint8_t b) {
        const float at = static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) *
                                                     std::clamp(t, 0.0f, 1.0f);
        return static_cast<std::uint8_t>(std::lround(at));
    };
    return Colour{channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b),
                  channel(from.a, to.a)};
}

Colour readable(Colour colour, Colour against, float least) noexcept {
    const Colour far = luminance(against) < darkBelow ? Colour{255, 255, 255, colour.a}
                                                      : Colour{0, 0, 0, colour.a};
    for (int shade = 0; shade < shades; ++shade) {
        const Colour tried = mixed(colour, far, static_cast<float>(shade) / shades);
        if (contrast(tried, against) >= least) {
            return tried;
        }
    }
    return far;
}

} // namespace opensu::theme
