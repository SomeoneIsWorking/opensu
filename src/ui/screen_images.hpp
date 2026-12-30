// screen_images — the pictures interface-toolkit screens show, by file: a widget asks for a file
// as it lays out (a hidden window lays out but never paints), the image loader brings it in, again
// when the file was written since (a cover fitted anew in its place), and every picture goes when
// no screen is drawn; and the shipped icons and the consoles' glyphs a widget draws, as the shell's
// `IconAtlas` and `ConsoleArt` have them.
#pragma once

#include <cstddef>
#include <filesystem>
#include <map>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu2d/image_loader.hpp"
#include "gpu2d/texture.hpp"

#include "console_art.hpp"
#include "vector_icon.hpp"

namespace opensu::ui {

class ScreenImages {
  public:
    ScreenImages(gpu2d::ImageLoader& loader, IconAtlas& icons, ConsoleArt* consoles = nullptr)
        : loader_{loader}, icons_{icons}, consoles_{consoles} {
    }

    /// Asks for `file` when it was not, or was written since; an empty path asks for nothing.
    void want(const std::filesystem::path& file);
    /// The same decoded to fit in `side` pixels, for a picture drawn much smaller than a cover.
    void want(const std::filesystem::path& file, int side);
    /// The texture of `file`; null until it lands or when the file does not decode.
    [[nodiscard]] const gpu2d::Texture* find(const std::filesystem::path& file) const;
    [[nodiscard]] const gpu2d::Texture* find(const std::filesystem::path& file, int side) const;
    /// How many of the asked-for pictures are still loading.
    [[nodiscard]] std::size_t pending() const noexcept;
    /// `icon` as a white mask `pixels` square, to draw tinted; null until it lands.
    [[nodiscard]] const gpu2d::Texture* icon(Icon icon, int pixels) {
        return icons_.mask(icon, pixels);
    }
    /// The shipped SVG at `file` in its colours, with `swaps` made; null until it lands.
    [[nodiscard]] const gpu2d::Texture* picture(std::string_view file, int width, int height,
                                                const std::vector<svg::ColourSwap>& swaps) {
        return icons_.image(file, width, height, swaps);
    }
    /// The glyph of `system`, a mask `pixels` high or a picture; null when there is none.
    [[nodiscard]] const gpu2d::Texture* consoleGlyph(std::string_view system, int pixels) {
        return consoles_ == nullptr ? nullptr : consoles_->glyph(system, pixels);
    }
    /// Lets every picture go, cancelling those still loading.
    void clear() noexcept {
        images_.clear();
    }

  private:
    struct Image {
        gpu2d::ImageHandle handle;
        /// When the file was written as it was asked for.
        std::filesystem::file_time_type written;
    };

    gpu2d::ImageLoader& loader_;
    IconAtlas& icons_;
    ConsoleArt* consoles_;
    /// By file and the size it is decoded to fit in.
    std::map<std::pair<std::filesystem::path, int>, Image> images_;
};

} // namespace opensu::ui
