// empty_shelf — what a dark home style shows in place of its games: the spinner while the library
// loads, else a few words.
#pragma once

#include <string>

#include "gpu2d/ui/typesetter.hpp"

#include "paint.hpp"

namespace opensu::ui {

struct EmptyShelf {
    /// Where the games would stand; what it shows is in the middle.
    Rect place{};
    /// Pixels per unit of the style's drawing.
    float unit{1.0f};
    bool loading{false};
    /// What it says when nothing loads.
    std::string words{};
    /// The clock the spinner turns by.
    double seconds{};
};
void paintEmptyShelf(Canvas& canvas, gpu2d::ui::Typesetter& text, const EmptyShelf& shelf,
                     float alpha);

} // namespace opensu::ui
