// logo_backing — what a game's logo stands on. Logos are drawn for a light or a dark place, and
// nothing in the file says which; one that would not read gets a soft glow or shade in its own
// shape behind it. The logo's own colours never change.
#pragma once

#include "gpu2d/image/bitmap.hpp"

namespace opensu::ui {

/// `logo` with `margin` clear pixels round it. Behind it, when too little of it stands out on a
/// dark ground, a pale glow; on a `light` ground, when pale parts of it stand straight on the
/// ground, a dark shade.
[[nodiscard]] gpu2d::image::Bitmap logoOnBacking(const gpu2d::image::Bitmap& logo, bool light,
                                                 int margin);

} // namespace opensu::ui
