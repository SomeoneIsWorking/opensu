// breadcrumb_painter — draws the breadcrumb trail as a glass pill with a chevron between levels.
#pragma once

#include <optional>

#include "breadcrumbs.hpp"
#include "glass.hpp"
#include "gpu2d/ui/typesetter.hpp"
#include "top_bar_metrics.hpp"

namespace opensu::ui {

class BreadcrumbPainter {
  public:
    explicit BreadcrumbPainter(gpu2d::ui::Typesetter& text) noexcept : text_{text} {
    }

    /// Where `trail` stands in `frame`: each label measured at the title pill's text size.
    [[nodiscard]] BreadcrumbLayout layout(const Trail& trail, const BreadcrumbFrame& frame,
                                          const TitlePillMetrics& text) const;

    /// Draws `trail` at `layout` in `look`. `hovered` is the level under the pointer.
    void paint(Canvas& canvas, const Trail& trail, const BreadcrumbLayout& layout,
               const TitlePillMetrics& text, float dp, const GlassLook& look,
               std::optional<std::size_t> hovered) const;

  private:
    gpu2d::ui::Typesetter& text_;
    GlassPainter glass_;
};

} // namespace opensu::ui
