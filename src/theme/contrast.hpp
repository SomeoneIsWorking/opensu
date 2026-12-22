// contrast — how readable one colour is on another (WCAG 2), and the nearest shade that is.
#pragma once

#include "interface_theme.hpp"

namespace opensu::theme {

/// The least contrast body text keeps with what it stands on.
inline constexpr float textContrast = 4.5f;

/// Relative luminance, 0 to 1, from sRGB.
[[nodiscard]] float luminance(Colour colour) noexcept;
/// 1 (none) to 21 (black on white).
[[nodiscard]] float contrast(Colour a, Colour b) noexcept;
/// `from` moved `t` of the way to `to`, alpha included.
[[nodiscard]] Colour mixed(Colour from, Colour to, float t) noexcept;
/// `colour`, darkened or lightened no further than it takes to stand out from `against` by `least`.
[[nodiscard]] Colour readable(Colour colour, Colour against, float least = textContrast) noexcept;

} // namespace opensu::theme
