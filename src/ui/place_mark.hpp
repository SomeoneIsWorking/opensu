// place_mark — the mark beside a place in a home style's own list: its icon, its console's glyph,
// or a menu's three lines.
#pragma once

#include "console_art.hpp"
#include "control_mark.hpp"
#include "home_places.hpp"

namespace opensu::ui {

struct PlaceMarks {
    IconAtlas& icons;
    ConsoleArt& consoles;
};

/// Draws `glyph`, a console's, to fit `size` square about `centre`.
void paintGlyph(Canvas& canvas, const gpu2d::Texture& glyph, Point centre, float size, Colour ink);
/// Draws the mark of `place` `size` square about `centre`; nothing while it loads.
void paintPlaceMark(Canvas& canvas, const PlaceMarks& marks, const HomePlace& place, Point centre,
                    float size, Colour ink);

} // namespace opensu::ui
