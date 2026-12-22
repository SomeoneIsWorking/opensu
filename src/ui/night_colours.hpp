// night_colours — the colours of a home style that is dark in every theme: the theme's own ground
// when that is dark, else night with a little of the theme's accent.
#pragma once

#include "paint.hpp"
#include "theme/interface_theme.hpp"

namespace opensu::ui {

struct NightColours {
    Colour ground{};
    /// The theme's gradient, from its start to its end.
    Colour accent{};
    Colour accentEnd{};
};

[[nodiscard]] NightColours nightColours(const theme::Palette& palette) noexcept;

} // namespace opensu::ui
