// game_colours — a theme's palette in the colours of a game's art: its accents alone, each kept
// readable, or every colour of it.
#pragma once

#include "interface_theme.hpp"

namespace opensu::theme {

/// The two colours a game's art is remembered by; equal for art of one colour.
struct GameColours {
    Colour first;
    Colour second;

    bool operator==(const GameColours&) const = default;
};

/// The ground's wash, the accent and the focus in the game's colours; the inks stay the theme's.
[[nodiscard]] Palette inGameColours(const Palette& palette, const GameColours& game) noexcept;
/// Every colour in the hue of the game's first one, as bright as the theme has it, so what reads
/// well still does. Grays and what warns stay.
[[nodiscard]] Palette inGameHue(const Palette& palette, const GameColours& game) noexcept;

/// The colours `t` of the way from one palette to another; whether there are dots is `to`'s.
[[nodiscard]] Palette between(const Palette& from, const Palette& to, float t) noexcept;

} // namespace opensu::theme
