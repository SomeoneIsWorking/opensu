// unlock_notice_painter — draws an unlocked achievement: a solid card at the bottom right with its
// picture, "Achievement unlocked", its name and its text.
#pragma once

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/typesetter.hpp"
#include "paint.hpp"
#include "panel_fade.hpp"
#include "panel_inks.hpp"
#include "round_shape.hpp"
#include "screen_images.hpp"
#include "unlock_notice.hpp"

namespace opensu::ui {

class UnlockNoticePainter {
  public:
    UnlockNoticePainter(ScreenImages& images, gpu2d::ui::Typesetter& text) noexcept
        : images_{images}, text_{text} {
    }

    /// Draws in the interface theme's `palette`; the default palette's until set.
    void setPalette(const theme::Palette& palette) noexcept {
        inks_ = panelInksOf(palette);
    }
    /// Draws `unlock` in a frame of `size` at `dp` pixels per dp, off the device's `safe` edges.
    void paint(Canvas& canvas, const Unlock& unlock, Point size, float dp,
               const gpu2d::ui::Insets& safe, const PanelLook& look) const;

  private:
    void paintPicture(Canvas& canvas, const Unlock& unlock, const RoundRect& shape,
                      float alpha) const;

    ScreenImages& images_;
    gpu2d::ui::Typesetter& text_;
    PanelInks inks_{panelInksOf(theme::Palette{})};
};

} // namespace opensu::ui
