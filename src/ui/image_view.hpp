// image_view — a picture on an interface-toolkit screen: a file's image cropped to fill a rounded
// box of a fixed aspect, or shown whole inside its frame; a plain box of the control colour while
// it loads or when there is none, with the cover spinner while one is downloading or an icon; and a
// screen's ground with a picture faded across it.
#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <utility>

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widget.hpp"

#include "screen_images.hpp"

namespace opensu::ui {

/// A stand-in's icon, at its size in a box `width` wide; null until it lands.
[[nodiscard]] const gpu2d::Texture* standInMask(ScreenImages& images, Icon icon, float width);
/// Paints `mask` on a tinted `box` where a picture would be.
void paintStandIn(gpu2d::ui::Painter& painter, const gpu2d::Rect& box, const gpu2d::Texture* mask);

class ImageView final : public gpu2d::ui::Widget {
  public:
    /// `aspect` is width over height.
    ImageView(ScreenImages& images, std::filesystem::path file, float aspect)
        : images_{images}, file_{std::move(file)}, aspect_{aspect} {
        images_.want(file_);
    }

    /// Shows the picture whole at its own shape, as large as the frame allows, placed across the
    /// frame by `across` and at its top; the box while it loads keeps the view's aspect.
    ImageView& whole(gpu2d::ui::Align across) noexcept {
        whole_ = across;
        return *this;
    }
    /// Shows the cover spinner on the box while there is no picture and `downloading` says one
    /// is on its way.
    ImageView& loading(std::function<bool()> downloading) {
        downloading_ = std::move(downloading);
        return *this;
    }
    /// Shows nothing while there is no picture, for one that stands on another picture.
    ImageView& bare() noexcept {
        bare_ = true;
        return *this;
    }
    /// Shows `icon` on a tinted box while there is no picture and none is on its way.
    ImageView& standIn(Icon icon) noexcept {
        standIn_ = icon;
        return *this;
    }

    [[nodiscard]] gpu2d::ui::Size measure(gpu2d::ui::LayoutContext& context,
                                          float maxWidth) override;
    void paint(gpu2d::ui::Painter& painter) const override;
    void print(gpu2d::ui::PrintContext& context) const override;

  private:
    /// The box a picture `width` x `height` is drawn in.
    [[nodiscard]] gpu2d::Rect box(float width, float height) const noexcept;

    ScreenImages& images_;
    std::filesystem::path file_;
    float aspect_;
    std::optional<gpu2d::ui::Align> whole_;
    std::function<bool()> downloading_;
    std::optional<Icon> standIn_;
    bool bare_{false};
};

/// The theme's ground with `file` cropped to fill it, faded nearly away, under the children; the
/// bare ground while it loads or when there is none.
class PictureBackdrop final : public gpu2d::ui::Backdrop {
  public:
    PictureBackdrop(ScreenImages& images, std::filesystem::path file)
        : images_{images}, file_{std::move(file)} {
        images_.want(file_);
    }

    void paint(gpu2d::ui::Painter& painter) const override;
    void print(gpu2d::ui::PrintContext& context) const override;

  private:
    ScreenImages& images_;
    std::filesystem::path file_;
};

/// The theme's ground with `file` across its top, cropped to fill that and shaded into the ground
/// at the left and below, under the children; the bare ground while it loads.
class WideBackdrop final : public gpu2d::ui::Backdrop {
  public:
    /// How much of the frame's height the picture takes.
    static constexpr float share = 0.68f;

    WideBackdrop(ScreenImages& images, std::filesystem::path file)
        : images_{images}, file_{std::move(file)} {
        images_.want(file_);
    }

    void paint(gpu2d::ui::Painter& painter) const override;
    void print(gpu2d::ui::PrintContext& context) const override;

  private:
    ScreenImages& images_;
    std::filesystem::path file_;
};

} // namespace opensu::ui
