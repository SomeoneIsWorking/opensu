#include "vector_icon.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace opensu::ui {
namespace {

bool sameColour(const gpu2d::Colour& a, const gpu2d::Colour& b) noexcept {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

bool sameSticker(const svg::StickerColours& a, const svg::StickerColours& b) noexcept {
    return sameColour(a.top, b.top) && sameColour(a.bottom, b.bottom) && sameColour(a.edge, b.edge);
}

bool sameSwaps(const std::vector<svg::ColourSwap>& a, const std::vector<svg::ColourSwap>& b) {
    return std::ranges::equal(a, b, [](const svg::ColourSwap& one, const svg::ColourSwap& other) {
        return sameColour(one.from, other.from) && sameColour(one.to, other.to);
    });
}

} // namespace

const gpu2d::Texture* IconAtlas::mask(Icon icon, int pixels) {
    return mask(iconFile(icon), pixels);
}

const gpu2d::Texture* IconAtlas::mask(std::string_view file, int pixels) {
    return find(file, pixels, pixels, Kind::Mask, {});
}

const gpu2d::Texture* IconAtlas::image(Icon icon, int width, int height) {
    return find(iconFile(icon), width, height, Kind::Colours, {});
}

const gpu2d::Texture* IconAtlas::image(std::string_view file, int width, int height,
                                       const std::vector<svg::ColourSwap>& swaps) {
    return find(file, width, height, Kind::Colours, {}, swaps);
}

const gpu2d::Texture* IconAtlas::sticker(Icon icon, int width, int height,
                                         const svg::StickerColours& colours) {
    return find(iconFile(icon), width, height, Kind::Sticker, colours);
}

const gpu2d::Texture* IconAtlas::find(std::string_view file, int width, int height, Kind kind,
                                      const svg::StickerColours& sticker,
                                      const std::vector<svg::ColourSwap>& swaps) {
    const auto found = std::ranges::find_if(entries_, [&](const Entry& entry) {
        return entry.file == file && entry.width == width && entry.height == height &&
               entry.kind == kind && sameSticker(entry.sticker, sticker) &&
               sameSwaps(entry.swaps, swaps);
    });
    if (found != entries_.end()) {
        return found->image.texture();
    }
    Entry wanted{.file = std::string{file},
                 .width = width,
                 .height = height,
                 .kind = kind,
                 .sticker = sticker,
                 .swaps = swaps,
                 .image = {}};
    std::string key = (assetsDir_ / wanted.file).string() + " " + std::to_string(wanted.width) +
                      "x" + std::to_string(wanted.height);
    if (wanted.kind == Kind::Mask) {
        key += " mask";
    }
    if (wanted.kind == Kind::Sticker) {
        key += " sticker " + std::to_string(svg::packedRgb(wanted.sticker.top)) + " " +
               std::to_string(svg::packedRgb(wanted.sticker.bottom)) + " " +
               std::to_string(svg::packedRgb(wanted.sticker.edge));
    }
    for (const svg::ColourSwap& swap : wanted.swaps) {
        key += " " + std::to_string(svg::packedRgb(swap.from)) + ">" +
               std::to_string(svg::packedRgb(swap.to));
    }
    wanted.image = images_.load(gpu2d::ImageRequest{
        .key = std::move(key),
        .decode = [path = assetsDir_ / wanted.file, width = wanted.width, height = wanted.height,
                   kind = wanted.kind, sticker = wanted.sticker, swaps = wanted.swaps](
                      std::string& error) -> std::optional<gpu2d::image::Bitmap> {
            std::optional<std::vector<unsigned char>> rgba;
            switch (kind) {
            case Kind::Colours:
                rgba = svg::rasterise(path, width, height, swaps);
                break;
            case Kind::Mask:
                rgba = svg::rasteriseMask(path, width);
                break;
            case Kind::Sticker:
                rgba = svg::rasteriseSticker(path, width, height, sticker);
                break;
            }
            if (!rgba) {
                error = "the SVG cannot be read";
                return std::nullopt;
            }
            return gpu2d::image::Bitmap{.width = width, .height = height, .rgba = std::move(*rgba)};
        },
        .filter = gpu2d::Filter::Linear});
    return entries_.emplace_back(std::move(wanted)).image.texture();
}

bool IconAtlas::pending() const noexcept {
    return std::ranges::any_of(entries_, [](const Entry& entry) {
        return entry.image.pending();
    });
}

void IconAtlas::wait() {
    for (const Entry& entry : entries_) {
        if (entry.image.pending()) {
            images_.wait(entry.image);
        }
    }
}

} // namespace opensu::ui
