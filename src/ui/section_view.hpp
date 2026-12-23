// section_view — how a section's shelf is presented: the grid's rows and columns, or Home's
// list with details, and how many tiles it shows at once. Pure, so the shell,
// the section change sound and the tests read one rule.
#pragma once

#include <cstddef>
#include <cstdint>

#include "config/config.hpp"
#include "library/sections.hpp"

namespace opensu::ui {

/// A grid's viewport (iiSU `wx2`).
struct Viewport {
    int rows{};
    int columns{};
};

/// The grid of Home and of Library: 3 rows, column-major, paged horizontally. Home
/// is iiSU's Quick Access grid (`go4.java:1942`); Library's is what the app shows with "Horizontal
/// Mode" on and Rows 3 (navigation.md §5.2, `roms_standard_light_categories.png`), not the 2 x 4 of
/// `ln0.java:62-73`.
inline constexpr Viewport gridViewport{3, 4};

enum class Presentation : std::uint8_t { Grid, List };

/// How a section draws its shelf, and a folder opened from it: the grid, but for Home in its List
/// layout.
[[nodiscard]] Presentation presentationOf(library::Section section, config::HomeMode home) noexcept;

/// How many tiles a section shows at once, which sizes the domino cue (iiSU `sq1` case 2): the
/// grid's cells (a list counts as many), but never more than the shelf holds.
[[nodiscard]] std::size_t visibleTiles(std::size_t items) noexcept;

} // namespace opensu::ui
