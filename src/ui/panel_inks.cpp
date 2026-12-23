#include "panel_inks.hpp"

#include "interface_theme.hpp"
#include "round_shape.hpp"

namespace opensu::ui {
namespace {

constexpr float opaque = 255.0f;

/// `colour` as it shows over the opaque `under`.
Colour over(Colour colour, Colour under) noexcept {
    const float share = static_cast<float>(colour.a) / opaque;
    colour.a = under.a;
    return mix(under, colour, share);
}

} // namespace

PanelInks panelInksOf(const theme::Palette& palette) noexcept {
    Colour ground = colourOf(palette.ground);
    ground.a = 255;
    const Colour panel = over(colourOf(palette.surface), ground);
    return PanelInks{.panel = panel,
                     .raised = over(colourOf(palette.controlFocused), panel),
                     .sunk = ground,
                     .chosen = over(colourOf(palette.selected), panel),
                     .ink = colourOf(palette.ink),
                     .inkSoft = colourOf(palette.inkMuted),
                     .accent = colourOf(palette.accentInk),
                     .rim = over(colourOf(palette.track), panel),
                     .fillStart = colourOf(palette.accent),
                     .fillEnd = colourOf(palette.accentEnd)};
}

} // namespace opensu::ui
