#include "settled_lines.hpp"

#include <cmath>

#include "gpu2d/ui/text_fit.hpp"

namespace opensu::ui {
namespace {

/// The one size lines are decided at.
constexpr float decidingSize = 64.0f;

} // namespace

std::vector<std::string_view> settledLines(gpu2d::ui::Typesetter& text, std::string_view words,
                                           float room, float size) {
    // Whole pixels, so rounding in the box's own size decides nothing.
    const float there = size > 0.0f ? std::round(room * decidingSize / size) : 0.0f;
    return gpu2d::ui::broken(text, words, there, decidingSize);
}

} // namespace opensu::ui
