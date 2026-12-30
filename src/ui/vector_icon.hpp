// vector_icon — the shipped SVG icons (`icon_catalogue`), rasterised at the size they are drawn so
// they stay sharp at any resolution: the launcher logos and a console art theme's SVG cards and
// glyphs as white masks to tint, openSU's own dock icons in their colours, a folder's tab
// icon as a sticker in the dock icons' style, and Quick settings' tab icons. `svg/svg_raster`
// rasterises them.
#pragma once

#include <cstdint>
#include <deque>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu2d/geometry.hpp"
#include "gpu2d/image_loader.hpp"
#include "gpu2d/texture.hpp"

#include "icon_catalogue.hpp"
#include "svg/svg_raster.hpp"

namespace opensu::ui {

/// The colours a folder's tab icon is drawn in as a sticker (`svg::rasteriseSticker`): Home's
/// (`home.svg`), and the chosen tab's (`home_selected.svg`).
inline constexpr svg::StickerColours folderSticker{.top = {0xC9, 0xA8, 0xFF, 255},
                                                   .bottom = {0x6A, 0x35, 0xF0, 255},
                                                   .edge = {0x43, 0x20, 0xB8, 255}};
inline constexpr svg::StickerColours folderStickerChosen{.top = {0xB8, 0x78, 0xFF, 255},
                                                         .bottom = {0x3F, 0xB8, 0xFF, 255},
                                                         .edge = {0x2F, 0x55, 0xD0, 255}};

/// Icon textures, one per icon, size and colouring, rasterised on the image loader's workers
/// from first use.
class IconAtlas {
  public:
    /// The icons are read from `assetsDir` and rasterised through `images`.
    IconAtlas(std::filesystem::path assetsDir, gpu2d::ImageLoader& images)
        : assetsDir_{std::move(assetsDir)}, images_{images} {
    }

    /// The icon as a white mask `pixels` square, to draw tinted; null until it lands or when it
    /// cannot be read.
    [[nodiscard]] const gpu2d::Texture* mask(Icon icon, int pixels);

    /// The SVG at `file` under the assets folder as a white mask `pixels` square; null until it
    /// lands or when it cannot be read.
    [[nodiscard]] const gpu2d::Texture* mask(std::string_view file, int pixels);

    /// The icon in its colours, fitted and centred in `width` x `height`; null until it lands or
    /// when it cannot be read.
    [[nodiscard]] const gpu2d::Texture* image(Icon icon, int width, int height);

    /// The SVG at `file` under the assets folder in its colours, with `swaps` made, fitted and
    /// centred in `width` x `height`; null until it lands or when it cannot be read.
    [[nodiscard]] const gpu2d::Texture* image(std::string_view file, int width, int height,
                                              const std::vector<svg::ColourSwap>& swaps);

    /// The line icon as a sticker in `colours` (`svg::rasteriseSticker`), fitted and centred in
    /// `width` x `height`; null until it lands or when it cannot be read.
    [[nodiscard]] const gpu2d::Texture* sticker(Icon icon, int width, int height,
                                                const svg::StickerColours& colours);

    /// Icons asked for that have not landed yet.
    [[nodiscard]] bool pending() const noexcept;
    /// Blocks until every icon asked for is decoded, for the loader's next upload; for a still
    /// frame.
    void wait();

  private:
    /// How an icon is drawn: in its own colours, as a white mask, or as a sticker.
    enum class Kind : std::uint8_t { Colours, Mask, Sticker };
    struct Entry {
        std::string file;
        int width{};
        int height{};
        Kind kind{};
        /// `Sticker`'s colours.
        svg::StickerColours sticker{};
        /// `Colours`' changed ones.
        std::vector<svg::ColourSwap> swaps{};
        gpu2d::ImageHandle image;
    };
    /// The texture of `file` drawn as `kind` at `width` x `height`, with `sticker` for a
    /// `Sticker` and `swaps` made in its colours; asked for when it is new.
    const gpu2d::Texture* find(std::string_view file, int width, int height, Kind kind,
                               const svg::StickerColours& sticker,
                               const std::vector<svg::ColourSwap>& swaps = {});

    std::filesystem::path assetsDir_;
    gpu2d::ImageLoader& images_;
    std::deque<Entry> entries_;
};

} // namespace opensu::ui
