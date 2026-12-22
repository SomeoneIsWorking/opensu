// game_colours — a theme's palette in the colours of a game's art: the ground's wash, the accent
// and the focus, each kept readable; the inks stay the theme's.
#pragma once

#include "interface_theme.hpp"

namespace opensu::theme {

/// The two colours a game's art is remembered by; equal for art of one colour.
struct GameColours {
    Colour first;
    Colour second;

    bool operator==(const GameColours&) const = default;
};

[[nodiscard]] Palette inGameColours(const Palette& palette, const GameColours& game) noexcept;

/// The colours `t` of the way from one palette to another; what is no colour is `to`'s.
[[nodiscard]] Palette between(const Palette& from, const Palette& to, float t) noexcept;

} // namespace opensu::theme
