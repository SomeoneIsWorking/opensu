// logo_light — a game's logo made light enough for a dark scene. Logos are drawn for a light or a
// dark place, and nothing in the file says which.
#pragma once

#include "gpu2d/image/bitmap.hpp"

namespace opensu::ui {

/// `logo` as it is when enough of it stands out on a dark ground; else brighter in its own colours,
/// or near white when it has next to no light of its own.
[[nodiscard]] gpu2d::image::Bitmap litForDark(gpu2d::image::Bitmap logo);

} // namespace opensu::ui
