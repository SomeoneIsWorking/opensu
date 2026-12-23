#include "list_painter.hpp"

#include <algorithm>
#include <string>

#include "round_shape.hpp"

namespace opensu::ui {
namespace {

// navigation.md §5.3: the words are #4D4655 in the light theme, white in the dark.
constexpr Colour lightInk{0x4D, 0x46, 0x55, 255};
constexpr Colour darkInk{0xFF, 0xFF, 0xFF, 255};
// A focused row's band, its words' capital heights and inks, and the pane's.
constexpr float rowBandAlpha = 0.09f;
constexpr float rowRadiusDp = 10.0f;
constexpr float rowTextGapDp = 14.0f;
constexpr float rowTitleCapDp = 13.0f;
constexpr float rowNoteCapDp = 9.0f;
constexpr float rowLinesGapDp = 7.0f;
constexpr float noteAlpha = 0.62f;
constexpr float detailsTitleCapDp = 20.0f;
constexpr float detailsLineCapDp = 10.5f;
constexpr float detailsLinePitchDp = 24.0f;
constexpr float detailsLinesDropDp = 18.0f;

Colour inkOf(bool dark, float alpha) noexcept {
    return withAlpha(dark ? darkInk : lightInk, alpha);
}

} // namespace

std::string ListPainter::fitted(std::string_view text, float size, float width) {
    if (text_.measure(text, size) <= width) {
        return std::string{text};
    }
    constexpr std::string_view ellipsis = "\xE2\x80\xA6";
    std::size_t keep = text.size();
    while (keep > 0) {
        --keep;
        // Cut only before a character's first byte.
        while (keep > 0 && (static_cast<unsigned char>(text[keep]) & 0xC0U) == 0x80U) {
            --keep;
        }
        std::string cut{text.substr(0, keep)};
        cut += ellipsis;
        if (text_.measure(cut, size) <= width) {
            return cut;
        }
    }
    return std::string{ellipsis};
}

void ListPainter::paintRow(Canvas& canvas, const ListRow& row, const ListStyle& style) {
    const Colour ink = inkOf(style.dark, style.alpha);
    if (row.focused) {
        canvas.fillRoundRect(onCanvas(row.row), rowRadiusDp * row.dp, withAlpha(ink, rowBandAlpha));
    }
    const float left = row.row.x + row.row.height + (rowTextGapDp * row.dp);
    const float width = std::max(row.row.right() - left - (rowTextGapDp * row.dp), 1.0f);
    const float titleCap = rowTitleCapDp * row.dp;
    const float noteCap = rowNoteCapDp * row.dp;
    const float block = titleCap + (rowLinesGapDp * row.dp) + noteCap;
    const float top = row.row.centreY() - (block * 0.5f);
    const float titleSize = titleCap / capHeightPerEm;
    text_.drawFromCapTop(canvas, fitted(row.title, titleSize, width), Point{left, top}, titleSize,
                         ink);
    const float noteSize = noteCap / capHeightPerEm;
    text_.drawFromCapTop(canvas, fitted(row.note, noteSize, width),
                         Point{left, top + titleCap + (rowLinesGapDp * row.dp)}, noteSize,
                         withAlpha(ink, noteAlpha * style.alpha));
}

void ListPainter::paintDetails(Canvas& canvas, const ListDetails& details, const ListStyle& style) {
    const Colour ink = inkOf(style.dark, style.alpha);
    const float width = std::max(details.pane.width, 1.0f);
    const float titleCap = detailsTitleCapDp * details.dp;
    const float titleSize = titleCap / capHeightPerEm;
    text_.drawFromCapTop(canvas, fitted(details.title, titleSize, width),
                         Point{details.pane.x, details.top}, titleSize, ink);
    const float lineSize = (detailsLineCapDp * details.dp) / capHeightPerEm;
    float y = details.top + titleCap + (detailsLinesDropDp * details.dp);
    for (const std::string& line : details.lines) {
        if (y > details.pane.bottom()) {
            break;
        }
        text_.drawFromCapTop(canvas, fitted(line, lineSize, width), Point{details.pane.x, y},
                             lineSize, withAlpha(ink, noteAlpha * style.alpha));
        y += detailsLinePitchDp * details.dp;
    }
}

} // namespace opensu::ui
