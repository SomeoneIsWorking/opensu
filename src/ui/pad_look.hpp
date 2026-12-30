// pad_look — what a controller looks like on a screen: the drawing of its make, and the colour the
// player gave it, which its drawing and its player badge take.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "gpu2d/geometry.hpp"

#include "gamepad/pad_source.hpp"
#include "svg/svg_raster.hpp"

namespace opensu::ui {

/// The makes there is a drawing of.
enum class PadMake : std::uint8_t { Xbox, PlayStation, SwitchPro, JoyCons, Handheld };

/// The make of the pad called `name`; one no name tells is drawn as an Xbox controller, whose
/// layout every other one follows. `own` marks a handheld's own controls.
[[nodiscard]] PadMake padMake(std::string_view name, gamepad::JoyCons joyCons, bool own) noexcept;
/// Its drawing, under the assets folder, `padDrawingWidth` by `padDrawingHeight` in shape.
[[nodiscard]] std::string_view padDrawing(PadMake make) noexcept;
inline constexpr float padDrawingWidth = 256.0f;
inline constexpr float padDrawingHeight = 180.0f;

/// A colour a controller can be given.
struct PadColour {
    /// As it is kept.
    std::string_view key;
    std::string_view label;
    gpu2d::Colour body;
    gpu2d::Colour shade;
};

/// The colours offered; the first is none, which keeps the drawing's own.
[[nodiscard]] std::span<const PadColour> padColours() noexcept;
/// The colour kept as `key`; none for one not known.
[[nodiscard]] const PadColour& padColour(std::string_view key) noexcept;
/// What `colour` changes in a drawing.
[[nodiscard]] std::vector<svg::ColourSwap> padSwaps(const PadColour& colour);
/// The badge of player `player`'s controller: its colour, or one of the player number's.
[[nodiscard]] gpu2d::Colour padBadge(const PadColour& colour, std::size_t player) noexcept;

} // namespace opensu::ui
