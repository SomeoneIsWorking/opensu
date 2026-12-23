// control_mark — the mark on a control a home style draws itself: an icon, an angle to the left, or
// a menu's three lines.
#pragma once

#include "paint.hpp"
#include "vector_icon.hpp"

namespace opensu::ui {

/// Draws `icon` `size` square about `centre`; nothing while it loads.
void paintIconMark(Canvas& canvas, IconAtlas& icons, Icon icon, Point centre, float size,
                   Colour ink);
/// An angle pointing left: what Left goes to.
void paintLeftAngle(Canvas& canvas, Point centre, float size, Colour ink);
void paintMenuLines(Canvas& canvas, Point centre, float size, Colour ink);

} // namespace opensu::ui
