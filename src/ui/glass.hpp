// glass — the HUD's glass pill body (iiSU ea3.n with its fill from ea3.e), and the elevated pill
// the dock stands on (iiSU `ia3.Pill`, navigation.md §1.3).
#pragma once

#include "home_layout.hpp"
#include "paint.hpp"

namespace opensu::ui {

/// The HUD's glass chrome for a theme: the fill's variant and the ink drawn on it.
struct GlassLook {
    /// Dark or light variant, by the chrome's theme (iiSU `ya0.e`).
    bool dark{false};
    Colour ink;
};

/// How an elevated glass pill is drawn.
struct PillStyle {
    /// Dark or light variant, by the chrome's theme (iiSU `ya0.e`).
    bool dark{false};
    /// The border's width in pixels.
    float borderWidth{};
    /// Pixels per dp, which the shadow's dp sizes scale by.
    float dp{1.0f};
    /// Everything is drawn at this opacity, for a pill that fades.
    float alpha{1.0f};
};

class GlassPainter {
  public:
    /// A fully rounded pill over `body`, in the dark or light glass fill.
    void paint(Canvas& canvas, const Rect& body, bool dark) const;
    /// `body` with corners of `radius` pixels.
    void paint(Canvas& canvas, const Rect& body, float radius, bool dark) const;
    /// A capsule over `body` with the shadow, fill, tint and border of iiSU's `ia3.Pill`.
    void paintPill(Canvas& canvas, const Rect& body, const PillStyle& style) const;
};

} // namespace opensu::ui
