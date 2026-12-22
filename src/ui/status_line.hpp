// status_line — the battery and the clock in one line of plain words, for a home style that draws
// its own top line.
#pragma once

#include "gpu2d/ui/typesetter.hpp"

#include "home_style.hpp"
#include "paint.hpp"

namespace opensu::ui {

/// Its lengths in pixels: the words, the battery and what parts them.
struct StatusLine {
    float size{};
    float battery{};
    float gap{};
    /// Whether the battery's charge stands beside it in words.
    bool percent{true};

    [[nodiscard]] float width(gpu2d::ui::Typesetter& text, const HomeStyle::Status& status) const;
    /// Draws it from `start`, whose y is its middle.
    void paint(Canvas& canvas, gpu2d::ui::Typesetter& text, const HomeStyle::Status& status,
               Point start, Colour ink) const;
};

} // namespace opensu::ui
