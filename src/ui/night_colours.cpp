#include "night_colours.hpp"

#include "hud.hpp"
#include "interface_theme.hpp"
#include "round_shape.hpp"

namespace opensu::ui {
namespace {

constexpr Colour night = unpack(0x0b1018);
constexpr float accentShare = 0.10f;

} // namespace

NightColours nightColours(const theme::Palette& palette) noexcept {
    const Colour accent = colourOf(palette.accent);
    return NightColours{.ground = chromeDark(palette) ? colourOf(palette.ground)
                                                      : mix(night, accent, accentShare),
                        .accent = accent,
                        .accentEnd = colourOf(palette.accentEnd)};
}

} // namespace opensu::ui
