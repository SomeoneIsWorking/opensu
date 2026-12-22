// page_pill — draws Pages' page indicator (iiSU wf7.l, wf7.n).
#pragma once

#include "home_layout.hpp"
#include "paint.hpp"

namespace opensu::ui {

class PagePillPainter {
  public:
    struct Look {
        /// The dark or light chrome variant.
        bool dark{false};
        /// The dot of the page shown.
        Colour active;
    };

    /// Draws `pill`; `dp` is pixels per dp. Nothing is drawn for a pill with no dots.
    void paint(Canvas& canvas, const PagePill& pill, float dp, const Look& look) const;
};

} // namespace opensu::ui
