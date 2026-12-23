#include "control_mark.hpp"

#include <algorithm>
#include <cmath>

namespace opensu::ui {

void paintIconMark(Canvas& canvas, IconAtlas& icons, Icon icon, Point centre, float size,
                   Colour ink) {
    if (const gpu2d::Texture* mark = icons.mask(icon, static_cast<int>(std::lround(size)))) {
        canvas.image(mark->view(), wholeOf(*mark),
                     gpu2d::Rect{centre.x - size * 0.5f, centre.y - size * 0.5f, size, size}, ink);
    }
}

void paintLeftAngle(Canvas& canvas, Point centre, float size, Colour ink) {
    const float half = size * 0.36f;
    const float stroke = std::max(size * 0.13f, 1.0f);
    const Point tip{centre.x - half * 0.5f, centre.y};
    canvas.line(Point{centre.x + half * 0.5f, centre.y - half}, tip, stroke, ink);
    canvas.line(tip, Point{centre.x + half * 0.5f, centre.y + half}, stroke, ink);
}

void paintMenuLines(Canvas& canvas, Point centre, float size, Colour ink) {
    const float width = size * 0.8f;
    const float stroke = std::max(size * 0.09f, 1.0f);
    for (const float row : {-0.26f, 0.0f, 0.26f}) {
        canvas.fillRoundRect(gpu2d::Rect{centre.x - width * 0.5f,
                                         centre.y + row * size - stroke * 0.5f, width, stroke},
                             stroke * 0.5f, ink);
    }
}

} // namespace opensu::ui
