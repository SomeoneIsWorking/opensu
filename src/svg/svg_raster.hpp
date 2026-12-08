// svg_raster — an SVG file rasterised to RGBA at the size it is drawn, through nanosvg: the shell's
// icons (`ui/vector_icon`), the runner's touch controls and the macOS app icon (`svg_png.cpp`).
// nanosvg reads an objectBoundingBox gradient's unitless coordinates as pixels, so the SVGs give
// their gradients in userSpaceOnUse.
#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <vector>

#include "gpu2d/geometry.hpp"

namespace paintedwall::svg {

/// One colour of an SVG's paints drawn as another; matched on red, green and blue, and the
/// paint keeps its own opacity.
struct ColourSwap {
    gpu2d::Colour from;
    gpu2d::Colour to;
};

/// `colour`'s red, green and blue packed as nanosvg packs them, red in the low byte.
[[nodiscard]] unsigned int packedRgb(const gpu2d::Colour& colour) noexcept;

/// An SVG as a `width` x `height` RGBA image, unpremultiplied: scaled to fit, centred, its paints
/// swapped by `swaps` first. Nothing when the file cannot be read or parsed.
[[nodiscard]] std::optional<std::vector<unsigned char>>
rasterise(const std::filesystem::path& svg, int width, int height,
          std::span<const ColourSwap> swaps = {});

/// The colours a sticker is drawn in: its body's gradient from top to bottom, and the edge below.
struct StickerColours {
    gpu2d::Colour top;
    gpu2d::Colour bottom;
    gpu2d::Colour edge;
};

/// A line icon (one group of 2-unit strokes on a 0 0 24 24 grid, `ui/vector_icon`'s folder icons)
/// drawn as the dock's own icons are: its shapes filled white inside a thick rim of the body's
/// gradient, over the edge's shadow, with the strokes marked `class="detail"` drawn on the white in
/// the gradient; framed on its shapes and rim, scaled to fit `width` x `height` and centred.
/// Nothing when the file cannot be read or is no such icon.
[[nodiscard]] std::optional<std::vector<unsigned char>>
rasteriseSticker(const std::filesystem::path& svg, int width, int height,
                 const StickerColours& colours);

/// An SVG as a `pixels`-square RGBA mask: white, its coverage in alpha, centred and scaled to
/// fit. Nothing when the file cannot be read or parsed.
[[nodiscard]] std::optional<std::vector<unsigned char>>
rasteriseMask(const std::filesystem::path& svg, int pixels);

} // namespace paintedwall::svg
