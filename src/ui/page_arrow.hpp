// page_arrow — draws Pages' previous and next page arrows (iiSU nx2.o).
#pragma once

#include "home_layout.hpp"
#include "paint.hpp"

namespace paintedwall::ui {

class PageArrowPainter {
  public:
    /// Draws whichever arrows `arrows` holds, in the dark or light chrome variant.
    void paint(Canvas& canvas, const PageArrows& arrows, bool dark) const;
};

} // namespace paintedwall::ui
