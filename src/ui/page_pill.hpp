// page_pill — draws Pages' page indicator (iiSU wf7.l, wf7.n).
#pragma once

#include "home_layout.hpp"
#include "paint.hpp"

namespace paintedwall::ui {

class PagePillPainter {
  public:
    /// Draws `pill` in the dark or light chrome variant; `dp` is pixels per dp. Nothing is drawn
    /// for a pill with no dots.
    void paint(Canvas& canvas, const PagePill& pill, float dp, bool dark) const;
};

} // namespace paintedwall::ui
