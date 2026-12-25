#include "place_mark.hpp"

#include <algorithm>
#include <cmath>

namespace opensu::ui {

void paintGlyph(Canvas& canvas, const gpu2d::Texture& glyph, Point centre, float size, Colour ink) {
    const auto width = std::max(static_cast<float>(glyph.width()), 1.0f);
    const auto height = std::max(static_cast<float>(glyph.height()), 1.0f);
    const float fit = std::min(size / width, size / height);
    canvas.image(glyph.view(), wholeOf(glyph),
                 gpu2d::Rect{centre.x - width * fit * 0.5f, centre.y - height * fit * 0.5f,
                             width * fit, height * fit},
                 ink);
}

void paintPlaceMark(Canvas& canvas, const PlaceMarks& marks, const HomePlace& place, Point centre,
                    float size, Colour ink) {
    if (place.lines) {
        paintMenuLines(canvas, centre, size, ink);
        return;
    }
    if (!place.console.empty()) {
        const auto pixels = static_cast<int>(std::lround(size));
        if (const gpu2d::Texture* glyph = marks.consoles.glyph(place.console, pixels)) {
            paintGlyph(canvas, *glyph, centre, size, ink);
            return;
        }
        paintIconMark(canvas, marks.icons, Icon::QuickGamepad, centre, size, ink);
        return;
    }
    if (place.icon) {
        paintIconMark(canvas, marks.icons, *place.icon, centre, size, ink);
    }
}

} // namespace opensu::ui
