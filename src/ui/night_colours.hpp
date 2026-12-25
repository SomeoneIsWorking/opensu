// night_colours — the colours of a home style that stands on the game's art. It is dark in every
// theme: the theme's own ground when that is dark, else night with a little of the theme's accent;
// a light theme may have it light (`Home::lightArt`).
#pragma once

#include "gpu2d/ui/ground.hpp"

#include "paint.hpp"
#include "theme/interface_theme.hpp"

namespace opensu::ui {

struct NightColours {
    Colour ground{};
    /// The theme's gradient, from its start to its end.
    Colour accent{};
    Colour accentEnd{};
    /// What is written on that gradient.
    Colour onAccent{white};
    /// The ground with the theme's wash, where the ground is the theme's.
    gpu2d::ui::Ground washed{};
    /// Whether the words are light on dark.
    bool dark{true};
    Colour words{white};
    /// What is less than a heading.
    Colour softWords{white};
};

/// Light in a light theme when `light`.
[[nodiscard]] NightColours nightColours(const theme::Palette& palette, bool light = false) noexcept;

} // namespace opensu::ui
