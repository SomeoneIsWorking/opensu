// picture_header — the head of a card: a picture across its top, shaded at the foot where the title
// stands; the theme's accent while the picture loads or when there is none.
#pragma once

#include <filesystem>
#include <string>
#include <utility>

#include "gpu2d/ui/widget.hpp"

#include "screen_images.hpp"

namespace opensu::ui {

class PictureHeader final : public gpu2d::ui::Widget {
  public:
    PictureHeader(ScreenImages& images, std::filesystem::path picture, std::string title)
        : images_{images}, picture_{std::move(picture)}, title_{std::move(title)} {
        images_.want(picture_);
    }

    [[nodiscard]] gpu2d::ui::Size measure(gpu2d::ui::LayoutContext& context,
                                          float maxWidth) override;
    void paint(gpu2d::ui::Painter& painter) const override;
    void print(gpu2d::ui::PrintContext& context) const override;

  private:
    ScreenImages& images_;
    std::filesystem::path picture_;
    std::string title_;
};

} // namespace opensu::ui
