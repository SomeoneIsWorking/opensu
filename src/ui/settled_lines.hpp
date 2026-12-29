// settled_lines — text broken into the same lines at every size its box is drawn in, for a box that
// grows or shrinks: fonts are measured at quarter pixels, so a line that just fits at one size does
// not at the next.
#pragma once

#include <string_view>
#include <vector>

#include "gpu2d/ui/typesetter.hpp"

namespace opensu::ui {

/// `text` in the lines `gpu2d::ui::broken` makes of it in `room` pixels at `size`, decided by the
/// proportion of the two alone.
[[nodiscard]] std::vector<std::string_view>
settledLines(gpu2d::ui::Typesetter& text, std::string_view words, float room, float size);

} // namespace opensu::ui
