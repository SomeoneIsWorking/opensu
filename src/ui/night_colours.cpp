#include "night_colours.hpp"

#include "hud.hpp"
#include "interface_theme.hpp"
#include "round_shape.hpp"

namespace opensu::ui {
namespace {

constexpr Colour night = unpack(0x0b1018);
constexpr float accentShare = 0.10f;
constexpr Colour nightSoft = unpack(0xdfe8f5);

} // namespace

NightColours nightColours(const theme::Palette& palette, bool light) noexcept {
    const Colour accent = colourOf(palette.accent);
    NightColours out{.accent = accent,
                     .accentEnd = colourOf(palette.accentEnd),
                     .onAccent = colourOf(palette.onAccent)};
    out.dark = chromeDark(palette) || !light;
    if (chromeDark(palette) || light) {
        out.ground = colourOf(palette.ground);
        out.washed = {.top = out.ground,
                      .bottom = out.ground,
                      .washStart = colourOf(palette.washStart),
                      .washEnd = colourOf(palette.washEnd)};
        out.words = colourOf(palette.ink);
        out.softWords = colourOf(palette.inkMuted);
    } else {
        out.ground = mix(night, accent, accentShare);
        out.washed = {.top = out.ground, .bottom = out.ground};
        out.softWords = nightSoft;
    }
    return out;
}

} // namespace opensu::ui
