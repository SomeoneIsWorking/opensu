#include "empty_shelf.hpp"

#include <algorithm>
#include <vector>

#include "gpu2d/ui/text_fit.hpp"

#include "progress_spinner.hpp"
#include "round_shape.hpp"
#include "words_at.hpp"

namespace opensu::ui {
namespace {

// In units.
constexpr float spinnerSize = 60.0f;
constexpr float wordsSize = 20.0f;
constexpr float wordsWidth = 560.0f;
constexpr float margin = 16.0f;
constexpr float wordsShare = 0.80f;

} // namespace

void paintEmptyShelf(Canvas& canvas, gpu2d::ui::Typesetter& text, const EmptyShelf& shelf,
                     float alpha) {
    const Point centre{shelf.place.centreX(), shelf.place.centreY()};
    if (shelf.loading) {
        const float side = spinnerSize * shelf.unit;
        drawCoverLoading(canvas, Rect{centre.x - side * 0.5f, centre.y - side * 0.5f, side, side},
                         alpha, shelf.seconds);
        return;
    }
    const float size = wordsSize * shelf.unit;
    const float room =
        std::min(wordsWidth * shelf.unit, shelf.place.width - 2.0f * margin * shelf.unit);
    const std::vector<std::string> lines = gpu2d::ui::wrapped(text, shelf.words, room, size);
    const float pitch = text.lineHeight(size);
    float y = centre.y - pitch * static_cast<float>(lines.size() - 1) * 0.5f;
    for (const std::string& each : lines) {
        wordsAt(canvas, text, each, Point{centre.x - text.measure(each, size) * 0.5f, y}, size,
                withAlpha(white, alpha * wordsShare));
        y += pitch;
    }
}

} // namespace opensu::ui
