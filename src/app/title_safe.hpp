// title_safe — the part of a television's picture its bezel and overscan leave visible.
#pragma once

#include <algorithm>

#include "gpu2d/gpu_window.hpp"
#include "gpu2d/ui/widget.hpp"

namespace opensu::app {

/// The share of the picture kept clear at each edge.
inline constexpr float titleSafeShare = 0.05f;

/// `insets` moved in to the title-safe area of a television's `picture` where they are less.
[[nodiscard]] inline gpu2d::ui::Insets titleSafe(const gpu2d::ui::Insets& insets,
                                                 gpu2d::PixelSize picture) {
    const float across = static_cast<float>(picture.width) * titleSafeShare;
    const float down = static_cast<float>(picture.height) * titleSafeShare;
    return gpu2d::ui::Insets{.left = std::max(insets.left, across),
                             .top = std::max(insets.top, down),
                             .right = std::max(insets.right, across),
                             .bottom = std::max(insets.bottom, down)};
}

} // namespace opensu::app
