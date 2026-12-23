#include "list_layout.hpp"

#include <algorithm>
#include <cmath>

#include "gpu2d/ui/scroll_bar.hpp"

namespace opensu::ui {
namespace {

// A row's height and the gap under it at the default icon size, the list's share of the band's
// width between its least and most, the margins, and where the focused row rests.
constexpr float listRowDp = 64.0f;
constexpr float listGapDp = 6.0f;
constexpr float listShare = 0.42f;
constexpr float listLeastDp = 300.0f;
constexpr float listMostDp = 560.0f;
constexpr float listMarginDp = 24.0f;
constexpr float listPaneGapDp = 32.0f;
constexpr float listFocusRest = 0.4f;

} // namespace

ListLayout::ListLayout(const ListInput& input) : dp_{input.dp} {
    const float scale = iconScale(input.iconLevel) / iconScale(defaultIconLevel);
    rowHeight_ = listRowDp * input.dp * scale;
    gap_ = listGapDp * input.dp;
    const float margin = listMarginDp * input.dp;
    const float top = input.topInset + margin * 0.5f;
    const float bottom = std::max(input.height - input.bottomInset - margin, top + 1.0f);
    const float band = bottom - top;
    const float left = input.leftInset + margin;
    const float usable =
        std::max(input.width - input.leftInset - input.rightInset - 2.0f * margin, 1.0f);
    const float width = std::min(
        std::clamp(usable * listShare, listLeastDp * input.dp, listMostDp * input.dp), usable);
    const float bar = gpu2d::ui::scrollBarDp * input.dp;
    column_ = Rect{left, top, width, band};
    const float paneLeft = left + width + listPaneGapDp * input.dp;
    details_ =
        Rect{paneLeft, top,
             std::max(input.width - input.rightInset - margin - 2.0f * bar - paneLeft, 0.0f), band};
    scrollTrack_ = Rect{input.width - input.rightInset - bar * 2.0f, top, bar, band};
    if (input.count == 0) {
        return;
    }
    const float focus = std::clamp(input.focus, 0.0f, static_cast<float>(input.count - 1));
    const float pitch = rowHeight_ + gap_;
    const float whole = static_cast<float>(input.count) * pitch - gap_;
    const float offset = std::clamp((focus * pitch) - ((band - rowHeight_) * listFocusRest), 0.0f,
                                    std::max(whole - band, 0.0f));
    // Rows half a band past either edge are placed too, so their art loads before they show.
    const float from = offset - (band * 0.5f);
    const float to = offset + (band * 1.5f);
    const auto firstRow = static_cast<std::size_t>(std::max(std::floor(from / pitch), 0.0f));
    first_ = std::min(firstRow, input.count - 1);
    for (std::size_t i = first_; i < input.count; ++i) {
        const float y = static_cast<float>(i) * pitch;
        if (y > to) {
            break;
        }
        rects_.push_back(Rect{left, top + y - offset, width, rowHeight_});
    }
}

std::optional<std::size_t> ListLayout::rowAt(float x, float y) const noexcept {
    const auto row = std::ranges::find_if(rects_, [x, y](const Rect& rect) {
        return rect.contains(x, y);
    });
    if (row == rects_.end()) {
        return std::nullopt;
    }
    return first_ + static_cast<std::size_t>(row - rects_.begin());
}

Rect ListLayout::artOf(const Rect& row) noexcept {
    return Rect{row.x, row.y, row.height, row.height};
}

} // namespace opensu::ui
