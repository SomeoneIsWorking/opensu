// interface_text — the interface theme's face, else openSU's own (Cal Sans), hinted and
// kerned: what every painter and the interface toolkit draw words with. Letters it lacks (Chinese,
// Greek and the like) come from the system's typefaces.
#pragma once

#include <filesystem>
#include <memory>
#include <string_view>
#include <utility>

#include <SDL3/SDL_gpu.h>

#include "gpu2d/text.hpp"
#include "gpu2d/ui/typesetter.hpp"

namespace opensu::ui {

/// openSU's own face, and the one codes are drawn in, whose letters and digits all differ.
inline constexpr const char* calSans = "CalSans-Regular.ttf";
inline constexpr const char* codeFace = "AtkinsonHyperlegibleMono-Bold.ttf";

/// Cal Sans's capital height as a share of the em (OS/2 sCapHeight 700 of 1000).
inline constexpr float capHeightPerEm = 0.70f;

class InterfaceText final : public gpu2d::ui::Typesetter {
  public:
    /// Faces are read from `assetsDir`, `own` when no theme names one; nothing is loaded until
    /// `load`.
    explicit InterfaceText(std::filesystem::path assetsDir, std::filesystem::path own = calSans)
        : assetsDir_{std::move(assetsDir)}, own_{std::move(own)} {
    }

    /// Loads the first face found onto `device`: the theme's, then openSU's own. Throws
    /// gpu2d::GpuError when none loads.
    void load(SDL_GPUDevice& device);
    /// Draws with `face` from now on (empty for openSU's own), loaded at once when a device
    /// is attached; a face that does not load is logged and openSU's own stands in.
    void useFace(const std::filesystem::path& face);
    /// Releases the labels the last frame did not draw. Once per frame, after it was submitted.
    void retire();
    void print(gpu2d::Fingerprint& out) const override;

    [[nodiscard]] float measure(std::string_view text, float size) override;
    [[nodiscard]] float lineHeight(float size) override;
    void draw(gpu2d::Canvas& canvas, std::string_view text, gpu2d::Point topLeft, float size,
              gpu2d::Colour colour) override;
    void drawOutline(gpu2d::Canvas& canvas, std::string_view text, gpu2d::Point topLeft, float size,
                     float outline, gpu2d::Colour colour) override;

    /// Draws the first character of `character` with the middle of its ink on `centre`.
    void drawInkCentred(gpu2d::Canvas& canvas, std::string_view character, gpu2d::Point centre,
                        float size, gpu2d::Colour colour);
    /// Draws `text` from `origin.x` with the tops of its capitals at `origin.y`.
    void drawFromCapTop(gpu2d::Canvas& canvas, std::string_view text, gpu2d::Point origin,
                        float size, gpu2d::Colour colour);

  private:
    [[nodiscard]] gpu2d::Text& face();

    std::filesystem::path assetsDir_;
    std::filesystem::path own_;
    /// The theme's face; empty for openSU's own.
    std::filesystem::path themeFace_;
    /// When that file was written, so one replaced in its place is loaded again.
    std::filesystem::file_time_type themeFaceWritten_{};
    SDL_GPUDevice* device_{};
    std::unique_ptr<gpu2d::Text> face_;
};

} // namespace opensu::ui
