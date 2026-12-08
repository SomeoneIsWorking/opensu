#include "svg_raster.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <nanosvg.h>
#include <nanosvgrast.h>

namespace paintedwall::svg {
namespace {

struct ImageDeleter {
    void operator()(NSVGimage* image) const noexcept {
        nsvgDelete(image);
    }
};
struct RasterizerDeleter {
    void operator()(NSVGrasterizer* rasterizer) const noexcept {
        nsvgDeleteRasterizer(rasterizer);
    }
};

constexpr std::size_t channels = 4;

/// nanosvg's packed colour, red in the low byte, as RGB without its alpha.
constexpr unsigned int rgbMask = 0x00FFFFFFu;

unsigned int swapped(unsigned int colour, std::span<const ColourSwap> swaps) noexcept {
    for (const ColourSwap& swap : swaps) {
        if ((colour & rgbMask) == packedRgb(swap.from)) {
            return (colour & ~rgbMask) | packedRgb(swap.to);
        }
    }
    return colour;
}

void swapPaint(NSVGpaint& paint, std::span<const ColourSwap> swaps) noexcept {
    if (paint.type == NSVG_PAINT_COLOR) {
        paint.color = swapped(paint.color, swaps);
        return;
    }
    if (paint.type == NSVG_PAINT_LINEAR_GRADIENT || paint.type == NSVG_PAINT_RADIAL_GRADIENT) {
        NSVGgradient& gradient = *paint.gradient;
        // nanosvg allocates the stops past the end of the struct.
        const std::span<NSVGgradientStop> stops{gradient.stops,
                                                static_cast<std::size_t>(gradient.nstops)};
        for (NSVGgradientStop& stop : stops) {
            stop.color = swapped(stop.color, swaps);
        }
    }
}

/// A sticker's strokes in its icon's units (a 24-unit grid): the rim, the white inside it, the
/// detail lines and how far the edge drops below.
constexpr float rimWidth = 5.5f;
constexpr float whiteWidth = 2.0f;
constexpr float detailWidth = 1.8f;
constexpr float edgeDrop = 1.5f;

/// What an icon's paths cover, strokes left out.
struct Bounds {
    float left;
    float top;
    float right;
    float bottom;
};

std::optional<Bounds> boundsOf(std::string svg) {
    const std::unique_ptr<NSVGimage, ImageDeleter> image{nsvgParse(svg.data(), "px", 96.0f)};
    if (image == nullptr || image->shapes == nullptr) {
        return std::nullopt;
    }
    Bounds bounds{image->shapes->bounds[0], image->shapes->bounds[1], image->shapes->bounds[2],
                  image->shapes->bounds[3]};
    for (const NSVGshape* shape = image->shapes->next; shape != nullptr; shape = shape->next) {
        bounds.left = std::min(bounds.left, shape->bounds[0]);
        bounds.top = std::min(bounds.top, shape->bounds[1]);
        bounds.right = std::max(bounds.right, shape->bounds[2]);
        bounds.bottom = std::max(bounds.bottom, shape->bounds[3]);
    }
    return bounds;
}

std::string text(const std::filesystem::path& svg) {
    std::ifstream file{svg, std::ios::binary};
    return std::string{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
}

std::string hex(const gpu2d::Colour& colour) {
    return std::format("#{:02x}{:02x}{:02x}", colour.r, colour.g, colour.b);
}

/// `icon` composed as a sticker (`rasteriseSticker`); nothing when it holds no group of strokes.
std::optional<std::string> stickerOf(std::string_view icon, const StickerColours& colours) {
    const std::size_t group = icon.find("<g");
    const std::size_t opened = icon.find('>', group);
    const std::size_t closed = icon.rfind("</g>");
    if (group == std::string_view::npos || opened == std::string_view::npos ||
        closed == std::string_view::npos || closed < opened) {
        return std::nullopt;
    }
    const std::string_view shapes = icon.substr(opened + 1, closed - opened - 1);
    std::string detail;
    for (std::size_t at = shapes.find('<'); at != std::string_view::npos;
         at = shapes.find('<', at + 1)) {
        const std::size_t end = shapes.find("/>", at);
        if (end == std::string_view::npos) {
            break;
        }
        const std::string_view element = shapes.substr(at, end + 2 - at);
        if (element.find("class=\"detail\"") != std::string_view::npos) {
            detail += element;
        }
        at = end;
    }
    // Framed tight on the shapes and their rim, as Home's own drawing is, so the grid's empty
    // margin does not shrink the sticker in its box.
    const std::optional<Bounds> drawn = boundsOf(std::string{icon});
    if (!drawn) {
        return std::nullopt;
    }
    constexpr float pad = rimWidth * 0.5f;
    constexpr std::string_view joins = R"(stroke-linecap="round" stroke-linejoin="round")";
    return std::format(
        R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="{6}" height="{7}" viewBox="{2} {3} {6} {7}">)svg"
        R"svg(<defs><linearGradient id="body" gradientUnits="userSpaceOnUse" x1="0" y1="{15}" x2="0" y2="{1}">)svg"
        R"svg(<stop offset="0" stop-color="{8}"/><stop offset="1" stop-color="{9}"/></linearGradient></defs>)svg"
        R"svg(<g fill="{10}" stroke="{10}" stroke-width="{11}" {0} transform="translate(0 {12})">{4}</g>)svg"
        R"svg(<g fill="url(#body)" stroke="url(#body)" stroke-width="{11}" {0}>{4}</g>)svg"
        R"svg(<g fill="#ffffff" stroke="#ffffff" stroke-width="{13}" {0}>{4}</g>)svg"
        R"svg(<g fill="none" stroke="url(#body)" stroke-width="{14}" {0}>{5}</g></svg>)svg",
        joins, drawn->bottom + pad, drawn->left - pad, drawn->top - pad, shapes, detail,
        drawn->right - drawn->left + 2.0f * pad, drawn->bottom - drawn->top + 2.0f * pad + edgeDrop,
        hex(colours.top), hex(colours.bottom), hex(colours.edge), rimWidth, edgeDrop, whiteWidth,
        detailWidth, drawn->top - pad);
}

std::optional<std::vector<unsigned char>> rasteriseText(std::string text, int width, int height,
                                                        std::span<const ColourSwap> swaps) {
    if (width <= 0 || height <= 0 || text.empty()) {
        return std::nullopt;
    }
    // nsvgParse edits the text in place.
    const std::unique_ptr<NSVGimage, ImageDeleter> image{nsvgParse(text.data(), "px", 96.0f)};
    if (image == nullptr || image->width <= 0.0f || image->height <= 0.0f) {
        return std::nullopt;
    }
    const std::unique_ptr<NSVGrasterizer, RasterizerDeleter> rasterizer{nsvgCreateRasterizer()};
    if (rasterizer == nullptr) {
        return std::nullopt;
    }
    if (!swaps.empty()) {
        for (NSVGshape* shape = image->shapes; shape != nullptr; shape = shape->next) {
            swapPaint(shape->fill, swaps);
            swapPaint(shape->stroke, swaps);
        }
    }
    const auto across = static_cast<float>(width);
    const auto down = static_cast<float>(height);
    const float scale = std::min(across / image->width, down / image->height);
    const float dx = (across - image->width * scale) * 0.5f;
    const float dy = (down - image->height * scale) * 0.5f;
    const auto count = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    std::vector<unsigned char> rgba(count * channels, 0);
    nsvgRasterize(rasterizer.get(), image.get(), dx, dy, scale, rgba.data(), width, height,
                  width * static_cast<int>(channels));
    return rgba;
}

} // namespace

unsigned int packedRgb(const gpu2d::Colour& colour) noexcept {
    return static_cast<unsigned int>(colour.r) | (static_cast<unsigned int>(colour.g) << 8u) |
           (static_cast<unsigned int>(colour.b) << 16u);
}

std::optional<std::vector<unsigned char>> rasterise(const std::filesystem::path& svg, int width,
                                                    int height, std::span<const ColourSwap> swaps) {
    return rasteriseText(text(svg), width, height, swaps);
}

std::optional<std::vector<unsigned char>> rasteriseSticker(const std::filesystem::path& svg,
                                                           int width, int height,
                                                           const StickerColours& colours) {
    std::optional<std::string> sticker = stickerOf(text(svg), colours);
    if (!sticker) {
        return std::nullopt;
    }
    return rasteriseText(*std::move(sticker), width, height, {});
}

std::optional<std::vector<unsigned char>> rasteriseMask(const std::filesystem::path& svg,
                                                        int pixels) {
    std::optional<std::vector<unsigned char>> rgba = rasterise(svg, pixels, pixels);
    if (!rgba) {
        return std::nullopt;
    }
    // The logos are single-colour marks; the tint picks the colour they are drawn in.
    for (std::size_t i = 0; i < rgba->size(); i += channels) {
        (*rgba)[i] = 255;
        (*rgba)[i + 1] = 255;
        (*rgba)[i + 2] = 255;
    }
    return rgba;
}

} // namespace paintedwall::svg
