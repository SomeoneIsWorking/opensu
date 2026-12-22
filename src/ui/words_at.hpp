// words_at — a line of words by its middle, as a home style lays its lines out.
#pragma once

#include <string_view>

#include "gpu2d/ui/typesetter.hpp"

#include "paint.hpp"

namespace opensu::ui {

/// Draws `text` from `start`, whose y is its middle.
inline void wordsAt(Canvas& canvas, gpu2d::ui::Typesetter& typesetter, std::string_view text,
                    Point start, float size, Colour colour) {
    typesetter.draw(canvas, text, Point{start.x, start.y - typesetter.lineHeight(size) * 0.5f},
                    size, colour);
}

} // namespace opensu::ui
