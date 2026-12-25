#include "game_colours.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "contrast.hpp"

namespace opensu::theme {
namespace {

/// An accent's saturation and lightness, whatever the art's: vivid, neither black nor pastel.
constexpr float leastSaturation = 0.6f;
constexpr float leastLightness = 0.48f;
constexpr float mostLightness = 0.62f;
/// How far round the wheel the second accent goes when the art has one colour; a warm one goes
/// back towards red.
constexpr float secondTurn = 1.0f / 9.0f;
constexpr float warmest = 20.0f / 360.0f;
/// The yellows, which turn olive once dark enough for white words; a hue there goes to the nearer
/// side, amber or green.
constexpr float amber = 42.0f / 360.0f;
constexpr float green = 110.0f / 360.0f;
/// How much of the accents the ground, its washes and a chosen tab take.
constexpr float groundShare = 0.05f;
constexpr float lightWashShare = 0.3f;
constexpr float darkWashShare = 0.38f;
constexpr float selectedShare = 0.4f;
/// How much of the ink a chosen tab takes at a time, and how often at most.
constexpr float inkStep = 0.03f;
constexpr int inkSteps = 12;
/// Above `textContrast`, for words on a tint of their own colour.
constexpr float tintedContrast = 5.7f;
/// Below this saturation a colour is a gray, which stays one.
constexpr float colourless = 0.02f;
/// Enough halvings of the lightness for a channel's last step.
constexpr int lightnessSteps = 12;

struct Hsl {
    float hue{};
    float saturation{};
    float lightness{};
};

Hsl hslOf(Colour colour) noexcept {
    const float r = static_cast<float>(colour.r) / 255.0f;
    const float g = static_cast<float>(colour.g) / 255.0f;
    const float b = static_cast<float>(colour.b) / 255.0f;
    const float high = std::max({r, g, b});
    const float low = std::min({r, g, b});
    const float span = high - low;
    const float lightness = (high + low) * 0.5f;
    if (span <= 0.0f) {
        return Hsl{0.0f, 0.0f, lightness};
    }
    float sixth = (r - g) / span + 4.0f;
    if (high == r) {
        sixth = (g - b) / span + (g < b ? 6.0f : 0.0f);
    } else if (high == g) {
        sixth = (b - r) / span + 2.0f;
    }
    return Hsl{sixth / 6.0f, span / (1.0f - std::abs(2.0f * lightness - 1.0f)), lightness};
}

Colour colourOf(const Hsl& hsl) noexcept {
    const float reach = hsl.saturation * std::min(hsl.lightness, 1.0f - hsl.lightness);
    const auto channel = [&hsl, reach](float offset) {
        const float k = std::fmod(offset + hsl.hue * 12.0f, 12.0f);
        const float value =
            hsl.lightness - reach * std::clamp(std::min(k - 3.0f, 9.0f - k), -1.0f, 1.0f);
        return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
    };
    return Colour{channel(0.0f), channel(8.0f), channel(4.0f), 255};
}

float clearOfOlive(float hue) noexcept {
    if (hue <= amber || hue >= green) {
        return hue;
    }
    return hue - amber < green - hue ? amber : green;
}

float turnFor(Colour colour) noexcept {
    const float hue = hslOf(colour).hue;
    return hue > warmest && hue < green ? -secondTurn : secondTurn;
}

/// `colour` as an accent, its hue turned by `turn` of the wheel.
Colour vivid(Colour colour, float turn) noexcept {
    Hsl hsl = hslOf(colour);
    hsl.hue = clearOfOlive(std::fmod(hsl.hue + turn + 1.0f, 1.0f));
    hsl.saturation = std::clamp(hsl.saturation, leastSaturation, 1.0f);
    hsl.lightness = std::clamp(hsl.lightness, leastLightness, mostLightness);
    return colourOf(hsl);
}

/// `ground` tinted by `share` of `accent`, still far enough from the inks that stand on it.
Colour tinted(Colour ground, Colour accent, float share, const Palette& palette) noexcept {
    return readable(readable(mixed(ground, accent, share), palette.inkFaint), palette.inkMuted);
}

/// A chosen tab: the surface tinted by `accent`, then by the ink until it stands apart from what is
/// behind it, which an accent as light as the ground does not.
Colour chosenTab(const Palette& tinted, Colour accent) noexcept {
    const Colour tint = mixed(tinted.surface, accent, selectedShare);
    Colour tab = readable(tint, tinted.ink);
    for (int step = 1; step <= inkSteps && (contrast(tab, tinted.ground) < tabContrast ||
                                            contrast(tab, tinted.washStart) < tabContrast);
         ++step) {
        tab = readable(mixed(tint, tinted.ink, inkStep * static_cast<float>(step)), tinted.ink);
    }
    return tab;
}

/// `colour` in `hue`, as saturated and as bright to the eye as it was, so that every contrast of
/// its palette stays.
Colour inHue(Colour colour, float hue) noexcept {
    Hsl hsl = hslOf(colour);
    if (hsl.saturation < colourless) {
        return colour;
    }
    hsl.hue = hue;
    const float bright = luminance(colour);
    float low = 0.0f;
    float high = 1.0f;
    for (int step = 0; step < lightnessSteps; ++step) {
        hsl.lightness = std::midpoint(low, high);
        (luminance(colourOf(hsl)) < bright ? low : high) = hsl.lightness;
    }
    Colour out = colourOf(hsl);
    out.a = colour.a;
    return out;
}

/// What says that something is wrong is the same red in every game's colours.
bool warns(Colour Palette::* colour) noexcept {
    return colour == &Palette::danger || colour == &Palette::toastError ||
           colour == &Palette::onToastError;
}

} // namespace

Palette inGameHue(const Palette& palette, const GameColours& game) noexcept {
    const float hue = hslOf(vivid(game.first, 0.0f)).hue;
    Palette out = palette;
    for (const PaletteColour& each : paletteColours) {
        if (!warns(each.colour)) {
            out.*each.colour = inHue(palette.*each.colour, hue);
        }
    }
    return out;
}

Palette inGameColours(const Palette& palette, const GameColours& game) noexcept {
    const Colour first = vivid(game.first, 0.0f);
    const Colour second =
        vivid(game.second, game.first == game.second ? turnFor(game.first) : 0.0f);
    const float wash = luminance(palette.groundTop) < 0.5f ? darkWashShare : lightWashShare;
    Palette out = palette;
    out.accent = first;
    out.accentEnd = second;
    out.focusRing = second;
    out.focusFill = readable(first, palette.onFocus);
    out.focusFillEnd = readable(second, palette.onFocus);
    out.accentInk = readable(second, palette.surface, tintedContrast);
    out.ground = tinted(palette.ground, first, groundShare, palette);
    out.groundTop = tinted(palette.groundTop, first, groundShare, palette);
    out.groundBottom = tinted(palette.groundBottom, second, groundShare, palette);
    out.washStart = tinted(palette.ground, first, wash, palette);
    out.washEnd = tinted(palette.ground, second, wash, palette);
    out.selected = chosenTab(out, first);
    return out;
}

Palette between(const Palette& from, const Palette& to, float t) noexcept {
    Palette out = to;
    for (const PaletteColour& each : paletteColours) {
        out.*each.colour = mixed(from.*each.colour, to.*each.colour, t);
    }
    return out;
}

} // namespace opensu::theme
