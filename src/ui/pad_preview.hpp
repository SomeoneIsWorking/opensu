// pad_preview — a pad's sticks and triggers drawn where they stand: each stick a circle with its
// dot as the pad plays it (after its calibration) over a faint dot where the pad reads it, and
// each trigger a bar filled as far as it plays, a faint mark where it reads. A line inside each
// circle traces the farthest the stick has played in each direction.
#pragma once

#include "gpu2d/ui/widget.hpp"

#include <array>

#include "gamepad/pad_translator.hpp"
#include "gamepad/stick_reach.hpp"

namespace opensu::ui {

class PadPreview final : public gpu2d::ui::Widget {
  public:
    /// `reach` is how far the left and right sticks have reached in each direction.
    PadPreview(gamepad::PadAxes axes, const std::array<gamepad::StickReach, 2>& reach)
        : axes_{axes}, reach_{reach} {
    }

    [[nodiscard]] gpu2d::ui::Size measure(gpu2d::ui::LayoutContext& context,
                                          float maxWidth) override;
    void paint(gpu2d::ui::Painter& painter) const override;
    /// The clock: the pad it shows moves under it.
    void print(gpu2d::ui::PrintContext& context) const override;

  private:
    gamepad::PadAxes axes_;
    std::array<gamepad::StickReach, 2> reach_;
};

} // namespace opensu::ui
