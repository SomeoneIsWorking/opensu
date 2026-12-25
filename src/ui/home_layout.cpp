#include "home_layout.hpp"

#include <algorithm>
#include <cmath>

#include "gpu2d/ui/scroll_bar.hpp"

namespace opensu::ui {
namespace {

// iiSU ix2: gapFraction 0.12, minGapPx 10.
constexpr float gapFraction = 0.12f;
constexpr float minGapPx = 10.0f;
// iiSU ul2.F: horizontal flow viewport inset 8 dp.
constexpr float horizontalFlowInsetDp = 8.0f;
// iiSU do2: Pages' content padding 12 dp, page gap 36 dp, peek 6 dp, minPageCellScale 0.92.
constexpr float wiiSuPaddingDp = 12.0f;
constexpr float wiiSuPageGapDp = 36.0f;
constexpr float wiiSuPeekDp = 6.0f;
constexpr float wiiSuMinPageCellScale = 0.92f;
// iiSU zj2: a page has at least 3 columns.
constexpr int wiiSuMinColumns = 3;
// A page arrow: its width as a share of the screen's and within these, its height over its width,
// and how far it stands from the edge.
constexpr float arrowShare = 0.045f;
constexpr float leastArrowDp = 28.0f;
constexpr float mostArrowDp = 44.0f;
constexpr float arrowShape = 1.52f;
constexpr float arrowInsetDp = 16.0f;
// A set page keeps this share of an arrow's width between the arrow and its first cell.
constexpr float setPageArrowGap = 0.5f;
// Rounding slack when counting the rows that fit, so an exact fit is not lost to float error.
constexpr float rowFitSlack = 0.001f;
// A screen with room for more shows more tiles, not larger ones: past these a row or column joins.
constexpr float mostCellDp = 220.0f;
constexpr float mostSetCellDp = 360.0f;
// A set page's cells are this much narrower or wider than the theme's shape at most, so that whole
// columns fill the width.
constexpr float leastSetWidth = 0.85f;
constexpr float mostSetWidth = 1.2f;

/// coerceIn, which is what iiSU's gk2.C is.
float clampTo(float value, float low, float high) noexcept {
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

int clampTo(int value, int low, int high) noexcept {
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

/// iiSU hx2.g's base padding, from the smaller viewport side.
float basePadding(float shortSide) noexcept {
    return clampTo(shortSide * 0.016f, 10.0f, 22.0f);
}

} // namespace

float HomeLayout::gapForCell(float cell) noexcept {
    // iiSU hx2.g: gmax = max(32, minGap).
    const float most = std::max(32.0f, minGapPx);
    return clampTo(clampTo(gapFraction, 0.02f, 0.18f) * cell, clampTo(minGapPx, 0.0f, most), most);
}

int HomeLayout::clampRows(int rows) noexcept {
    // iiSU ul2.F: rows 1..6.
    return clampTo(rows, 1, 6);
}

int HomeLayout::clampColumns(int columns) noexcept {
    // iiSU ul2.F: horizontal flow keeps columns minus a reduction of 0, at least 1.
    return std::max(columns, 1);
}

int HomeLayout::pageColumns(const PageInput& page) noexcept {
    const auto& [width, availableHeight, rows, spacing, pageGap, peek] = page;
    // iiSU zj2 works in whole pixels.
    const int lanes = std::max(rows, 1);
    const int gapPx = static_cast<int>(spacing);
    const int available = std::max(static_cast<int>(availableHeight), 1) - (lanes - 1) * gapPx;
    const int cellHeight = std::max(available, 0) / lanes;
    if (cellHeight <= 0) {
        return wiiSuMinColumns;
    }
    const auto peekPx =
        static_cast<float>(clampTo(static_cast<int>(peek), cellHeight / 4, cellHeight / 2));
    const float peekFraction = peekPx / static_cast<float>(std::max(cellHeight, 1));
    const int usable = std::max(static_cast<int>(width) - static_cast<int>(pageGap) * 2, 1);
    const int minCell = std::max(static_cast<int>(clampTo(wiiSuMinPageCellScale, 0.01f, 1.0f) *
                                                  static_cast<float>(cellHeight)),
                                 1);
    // The expansion limit is unlimited without bottom navigation (iiSU do2).
    const int most = std::max((usable + gapPx) / minCell, 2);
    const auto cellAt = [&](int count) {
        return static_cast<int>(static_cast<float>(usable - (count - 1) * gapPx) /
                                (2.0f * peekFraction + static_cast<float>(count)));
    };
    int count = 2;
    while (count < most && cellAt(count + 1) >= minCell) {
        ++count;
    }
    return std::max(count, wiiSuMinColumns);
}

HomeLayout::HomeLayout(const HomeLayoutInput& input)
    : mode_{input.mode}, width_{std::max(input.width, 1.0f)}, height_{std::max(input.height, 1.0f)},
      dp_{input.dp}, items_{input.items} {
    const bool paged = mode_ == ScrollMode::Paged;
    // iiSU zj2 subtracts Pages' content padding when it counts columns; hx2.g lays the grid out
    // without it (reference capture: Pages and Standard grids start at the same y).
    const float pad = paged ? wiiSuPaddingDp * dp_ : 0.0f;
    const float topInsetIn = input.topInset;
    const float bottomInsetIn = input.bottomInset;

    // iiSU hx2.g: Flow insets the viewport, clamped to 12% of the width; Paged does not.
    const float flowInset =
        paged ? 0.0f : clampTo(horizontalFlowInsetDp * dp_, 0.0f, width_ * 0.12f);
    viewportX_ = input.leftInset + flowInset;
    viewportWidth_ = std::max(width_ - input.leftInset - input.rightInset - flowInset * 2.0f, 1.0f);
    const float shortSide = std::min(viewportWidth_, height_);
    const float p = basePadding(shortSide);
    const float top = clampTo(topInsetIn, 0.0f, height_ * 0.45f);
    const float bottom = clampTo(bottomInsetIn, 0.0f, height_ * 0.45f);
    bottomEdge_ = height_ - bottom;
    // iiSU hx2.g: the trailing band is the base padding over a bottom inset. A set page keeps
    // room under it for the page pill, a padding either side.
    float tail = bottom > 0.0f ? p : clampTo(height_ * 0.045f, 28.0f, 56.0f);
    if (paged && input.page) {
        tail = pillHeight() + 2.0f * p;
    }
    const float content = std::max(height_ - top - bottom - p - tail, 1.0f);

    // A tall screen sizes its cells as a wide one of its width would, then fills its height.
    const float band = std::min(content, viewportWidth_);
    rows_ = clampRows(input.rows);
    if (!(paged && input.page)) {
        const float rowsAtMost = std::ceil(band / (mostCellDp * dp_) - rowFitSlack);
        rows_ = clampRows(std::max(rows_, static_cast<int>(rowsAtMost)));
    }
    const float pageGap = paged ? wiiSuPageGapDp * dp_ : 0.0f;
    const float peek = paged ? wiiSuPeekDp * dp_ : 0.0f;

    // iiSU hx2.g: the gap starts from the short side and is refined twice.
    float gap = clampTo(shortSide * 0.018f, 10.0f, 28.0f);
    for (int pass = 0; pass < 2; ++pass) {
        const float cell = std::max(
            (band - static_cast<float>(rows_ - 1) * gap) / static_cast<float>(rows_), 1.0f);
        gap = gapForCell(cell);
    }
    gap_ = gap;
    const float fitted =
        std::max((band - static_cast<float>(rows_ - 1) * gap_) / static_cast<float>(rows_), 1.0f);
    // iiSU hx2.g: a cell is at least min(150, 8.5% of the short side) and at most max(196, H).
    const float floorSize = 0.085f * shortSide;
    cellHeight_ =
        clampTo(fitted, std::min(150.0f, std::max(floorSize, fitted)), std::max(196.0f, height_));
    // Square cells: iiSU ul2.F's aspect ratio 1.0.
    cellWidth_ = clampTo(cellHeight_, std::min(180.0f, std::max(floorSize, cellHeight_)),
                         std::max(196.0f, viewportWidth_));
    if (paged && input.page) {
        layoutSetPage(*input.page, content, shortSide, input.iconLevel);
    } else if (input.dense && !paged) {
        layoutDense(*input.dense, content, input.iconLevel);
    } else if (clampIconLevel(input.iconLevel) != defaultIconLevel) {
        // The icon size scales the cell; the rows are as many as then fit.
        const float scaled = std::max(cellHeight_ * relativeIconScale(input.iconLevel), 1.0f);
        gap_ = gapForCell(scaled);
        const float fits = (content + gap_) / (scaled + gap_);
        rows_ = clampRows(static_cast<int>(fits + rowFitSlack));
        cellHeight_ = scaled;
        cellWidth_ = scaled;
    } else if (band < content) {
        const float fits = (content + gap_) / (cellHeight_ + gap_);
        rows_ = clampRows(static_cast<int>(fits + rowFitSlack));
    }

    if (setPage_) {
        const float pageWidth =
            static_cast<float>(columns_) * cellWidth_ + static_cast<float>(columns_ - 1) * gap_;
        pageSidePadding_ = (viewportWidth_ - pageWidth) * 0.5f;
        pageStride_ = viewportWidth_;
        pageCount_ = slotPages(perPage());
        slots_ = slotsFor();
    } else if (paged) {
        // STOPGAP: use the grid gap as zj2's spacing because the value iiSU passes is not traced.
        columns_ = clampColumns(
            pageColumns({width_, height_ - top - bottom - 2.0f * pad, rows_, gap_, pageGap, peek}));
        const auto reserved = static_cast<float>(columns_);
        const float between = static_cast<float>(columns_ - 1) * gap_;
        // iiSU hx2.g: cells shrink so a whole page plus both peeks and gaps fit.
        const float peekFraction = peek / std::max(cellWidth_, 1.0f);
        const float shrunk = std::max(
            (viewportWidth_ - pageGap * 2.0f - between) / (peekFraction * 2.0f + reserved), 1.0f);
        if (shrunk < cellWidth_) {
            cellWidth_ = shrunk;
            cellHeight_ = shrunk;
        }
        const float pageWidth = reserved * cellWidth_ + between;
        // iiSU hx2.g: a page that fits is centred, else padded by peek plus gap.
        const float centred = (viewportWidth_ - pageWidth) * 0.5f;
        const float peekPad = clampTo(peek, cellWidth_ * 0.25f, cellWidth_ * 0.5f) + pageGap;
        pageSidePadding_ = centred >= 0.0f ? centred : std::max(peekPad, 0.0f);
        pageStride_ = pageWidth + pageGap;
        const std::size_t perPage =
            static_cast<std::size_t>(columns_) * static_cast<std::size_t>(rows_);
        pageCount_ = slotPages(perPage);
        slots_ = slotsFor();
    } else {
        slots_ = slotsFor();
        // Fewer items than a screen holds take only the rows they need, so they spread across the
        // screen instead of stacking in its first column.
        const auto across =
            static_cast<std::size_t>(std::max((viewportWidth_ + gap_) / (cellWidth_ + gap_), 1.0f));
        const auto needed = static_cast<int>((slots_ + across - 1) / across);
        rows_ = clampTo(needed, 1, rows_);
        // iiSU hx2.g: a horizontal flow has as many columns as the slots need.
        columns_ = std::max(1, static_cast<int>((slots_ + static_cast<std::size_t>(rows_) - 1) /
                                                static_cast<std::size_t>(rows_)));
        pageCount_ = 1;
    }

    const float gridHeight =
        static_cast<float>(rows_) * cellHeight_ + static_cast<float>(rows_ - 1) * gap_;
    // iiSU hx2.g: centred in the band below the top inset, never above padding + inset.
    paddingTop_ = std::max(p + top, (height_ - top - bottom - tail - gridHeight) * 0.5f + top);
    // iiSU hx2.g: a horizontal flow not centred on both axes has no left padding.
    paddingLeft_ = paged ? pageSidePadding_ : 0.0f;
    computeMaxScroll();
}

void HomeLayout::layoutDense(const DenseCells& cells, float content, int iconLevel) {
    const float target = std::max(cellHeight_ * cells.scale * relativeIconScale(iconLevel), 1.0f);
    gap_ = gapForCell(target);
    rows_ = clampRows(static_cast<int>((content + gap_) / (target + gap_) + rowFitSlack));
    const float cell = std::max(
        (content - static_cast<float>(rows_ - 1) * gap_) / static_cast<float>(rows_), 1.0f);
    cellHeight_ = cell;
    cellWidth_ = std::max(cell * cells.aspect, 1.0f);
}

void HomeLayout::layoutSetPage(const SetPage& page, float content, float shortSide, int iconLevel) {
    setPage_ = true;
    rowMajor_ = page.rowMajor;
    const float aspect = std::max(page.aspect, 1.0f);
    const bool tall = content > viewportWidth_;
    // The page stands between the arrows, clear of them.
    const Rect arrow = arrowRect(true);
    const float side = arrow.right() - viewportX_ + arrow.width * setPageArrowGap;
    const float across = std::max(viewportWidth_ - 2.0f * side, 1.0f);
    const auto share = [this](float room, int cells) {
        const auto count = static_cast<float>(cells);
        return std::max((room - (count - 1.0f) * gap_) / count, 1.0f);
    };
    gap_ = clampTo(shortSide * 0.018f, 10.0f, 28.0f);
    if (tall) {
        columns_ = std::max(std::min(page.columns, rows_), 1);
        for (int pass = 0; pass < 2; ++pass) {
            gap_ = gapForCell(share(across, columns_) / aspect);
        }
        cellHeight_ = share(across, columns_) / aspect;
    } else {
        const auto fill = [&] {
            for (int pass = 0; pass < 2; ++pass) {
                gap_ = gapForCell(share(content, rows_));
            }
            cellHeight_ = share(content, rows_);
        };
        fill();
        while (cellHeight_ * aspect > mostSetCellDp * dp_ && clampRows(rows_ + 1) != rows_) {
            ++rows_;
            fill();
        }
    }
    const bool scaled = clampIconLevel(iconLevel) != defaultIconLevel;
    if (scaled) {
        // No larger than one cell the page can hold.
        cellHeight_ = std::max(
            std::min({cellHeight_ * relativeIconScale(iconLevel), across / aspect, content}), 1.0f);
        gap_ = gapForCell(cellHeight_);
    }
    if (!tall || scaled) {
        const float natural = cellHeight_ * aspect;
        const float fits = (across + gap_) / (natural + gap_);
        columns_ = std::max(static_cast<int>(std::lround(fits)), scaled ? 1 : page.columns);
        cellWidth_ = std::min(share(across, columns_), natural * mostSetWidth);
        if (cellWidth_ < natural * leastSetWidth) {
            cellHeight_ = cellWidth_ / aspect;
        }
    } else {
        cellWidth_ = cellHeight_ * aspect;
    }
    const float fits = (content + gap_) / (cellHeight_ + gap_);
    const int rowsFit = clampRows(static_cast<int>(fits + rowFitSlack));
    rows_ = tall || scaled ? rowsFit : std::max(rows_, rowsFit);
}

std::size_t HomeLayout::perPage() const noexcept {
    return static_cast<std::size_t>(columns_) * static_cast<std::size_t>(rows_);
}

GridCell HomeLayout::cellOnPage(std::size_t place, int page) const noexcept {
    const auto lanes = static_cast<std::size_t>(rowMajor_ ? columns_ : rows_);
    const auto along = static_cast<int>(place / lanes);
    const auto across = static_cast<int>(place % lanes);
    const int column = rowMajor_ ? across : along;
    const int row = rowMajor_ ? along : across;
    return GridCell{column, row, column, row, page};
}

std::vector<Rect> HomeLayout::emptyCells(float scroll) const {
    std::vector<Rect> cells;
    if (!setPage_) {
        return cells;
    }
    const std::size_t page = perPage();
    const int last = slotPages(page) - 1;
    for (std::size_t place = items_ - static_cast<std::size_t>(last) * page; place < page;
         ++place) {
        const GridCell cell = cellOnPage(place, last);
        cells.push_back(Rect{columnLeft(cell.left, last) + viewportX_ - scroll, rowTop(cell.top),
                             cellWidth_, cellHeight_});
    }
    return cells;
}

int HomeLayout::slotPages(std::size_t perPage) const noexcept {
    // Every page up to the one holding the last item; iiSU ou4.q's four-page minimum of empty
    // slots is left out, so a shelf never ends in blank tiles.
    const std::size_t used = items_ == 0 ? 0 : (items_ - 1) / perPage + 1;
    return std::max(1, static_cast<int>(used));
}

std::size_t HomeLayout::slotsFor() const noexcept {
    // An empty grid keeps one slot so focus always has a cell.
    return std::max<std::size_t>(items_, 1);
}

void HomeLayout::computeMaxScroll() {
    if (slots_ == 0) {
        maxScroll_ = 0.0f;
        return;
    }
    if (setPage_) {
        maxScroll_ = pageScroll(pageCount_ - 1);
        return;
    }
    // Slots run left to right, so the last one reaches furthest.
    const float right = contentRect(slotCount() - 1).right();
    // The last column stops at the right edge; nothing scrolls when every column fits.
    maxScroll_ = std::max(right + paddingLeft_ - viewportWidth_, 0.0f);
}

std::size_t HomeLayout::slotCount() const noexcept {
    return slots_;
}

GridCell HomeLayout::cellOf(std::size_t index) const noexcept {
    if (setPage_) {
        return cellOnPage(index % perPage(), static_cast<int>(index / perPage()));
    }
    // iiSU kj2.a0: horizontal flow fills column-major.
    const auto rows = static_cast<std::size_t>(rows_);
    const auto column = static_cast<int>(index / rows);
    const auto row = static_cast<int>(index % rows);
    if (mode_ == ScrollMode::Paged) {
        const int page = column / columns_;
        const int inPage = column % columns_;
        return GridCell{inPage, row, inPage, row, page};
    }
    return GridCell{column, row, column, row, 0};
}

int HomeLayout::pageOf(std::size_t index) const noexcept {
    return cellOf(index).page;
}

std::vector<GridCell> HomeLayout::cells() const {
    std::vector<GridCell> out;
    out.reserve(slots_);
    for (std::size_t index = 0; index < slots_; ++index) {
        out.push_back(cellOf(index));
    }
    return out;
}

float HomeLayout::columnLeft(int column, int page) const noexcept {
    // iiSU hx2.C: a page is offset by page x pageStride along the flow.
    return paddingLeft_ + static_cast<float>(page) * pageStride_ +
           static_cast<float>(column) * (cellWidth_ + gap_);
}

float HomeLayout::rowTop(int row) const noexcept {
    return paddingTop_ + static_cast<float>(row) * (cellHeight_ + gap_);
}

Rect HomeLayout::contentRect(std::size_t index) const noexcept {
    const GridCell cell = cellOf(index);
    // iiSU zz1.Z: a tile spans span x cell + (span - 1) x gap.
    const auto spanColumns = static_cast<float>(cell.right - cell.left + 1);
    const auto spanRows = static_cast<float>(cell.bottom - cell.top + 1);
    return Rect{
        columnLeft(cell.left, cell.page),
        rowTop(cell.top),
        spanColumns * cellWidth_ + (spanColumns - 1.0f) * gap_,
        spanRows * cellHeight_ + (spanRows - 1.0f) * gap_,
    };
}

Rect HomeLayout::canvasRect(std::size_t index, float scroll) const noexcept {
    Rect rect = contentRect(index);
    rect.x += viewportX_ - scroll;
    return rect;
}

SlotRange HomeLayout::visibleSlots(float scroll, float canvasWidth, float margin) const noexcept {
    if (setPage_) {
        // A page's slots are not in order across it, so the window is whole pages.
        const float pageWidth = viewportWidth_ - 2.0f * pageSidePadding_;
        const float origin = viewportX_ + pageSidePadding_ - scroll;
        const float stride = std::max(pageStride_, 1.0f);
        const auto pages = static_cast<float>(pageCount_);
        const float first =
            clampTo(std::floor((-margin - origin - pageWidth) / stride) + 1.0f, 0.0f, pages);
        const float last =
            clampTo(std::ceil((canvasWidth + margin - origin) / stride), first, pages);
        return SlotRange{std::min(static_cast<std::size_t>(first) * perPage(), slots_),
                         std::min(static_cast<std::size_t>(last) * perPage(), slots_)};
    }
    // A slot's left and right edges never decrease with its index, so each bound is a binary
    // search for the first slot past it.
    const auto firstWhere = [this](const auto& past) {
        std::size_t low = 0;
        std::size_t high = slots_;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2;
            if (past(middle)) {
                high = middle;
            } else {
                low = middle + 1;
            }
        }
        return low;
    };
    const std::size_t first = firstWhere([&](std::size_t slot) {
        return canvasRect(slot, scroll).right() > -margin;
    });
    const std::size_t last = firstWhere([&](std::size_t slot) {
        return canvasRect(slot, scroll).x >= canvasWidth + margin;
    });
    return SlotRange{first, std::max(first, last)};
}

std::optional<std::size_t> HomeLayout::slotAt(float scroll, float x, float y) const noexcept {
    const SlotRange near = visibleSlots(scroll, width_);
    for (std::size_t slot = near.first; slot < near.last; ++slot) {
        if (canvasRect(slot, scroll).contains(x, y)) {
            return slot;
        }
    }
    return std::nullopt;
}

std::size_t HomeLayout::slotOnPage(int page, int row, bool last) const noexcept {
    const auto rows = static_cast<std::size_t>(rows_);
    const auto columns = static_cast<std::size_t>(columns_);
    if (page < 0 || static_cast<std::size_t>(page) * columns * rows >= slots_) {
        return 0;
    }
    const std::size_t start = static_cast<std::size_t>(page) * columns * rows;
    if (row < 0 || row >= rows_) {
        return start;
    }
    if (rowMajor_) {
        // The row's first (or last) slot, in the page's last row when the row has none.
        const std::size_t held = std::min(slots_ - start, columns * rows);
        const std::size_t lane = std::min(static_cast<std::size_t>(row), (held - 1) / columns);
        const std::size_t inRow = std::min(held - lane * columns, columns);
        return start + lane * columns + (last ? inRow - 1 : 0);
    }
    // Column-major: the row's slot in the first (or last) column that has one on this page.
    for (std::size_t step = 0; step < columns; ++step) {
        const std::size_t column = last ? columns - 1 - step : step;
        const std::size_t slot = start + column * rows + static_cast<std::size_t>(row);
        if (slot < slots_) {
            return slot;
        }
    }
    return start;
}

std::optional<int> HomeLayout::pageAt(int currentPage, float x, float y) const {
    const PageArrows arrows = pageArrows(currentPage);
    if (arrows.previous && arrows.previous->contains(x, y)) {
        return currentPage - 1;
    }
    if (arrows.next && arrows.next->contains(x, y)) {
        return currentPage + 1;
    }
    const PagePill pill = pagePill(currentPage);
    if (pill.dots.empty() || !pill.body.contains(x, y)) {
        return std::nullopt;
    }
    int nearest = 0;
    for (std::size_t i = 0; i < pill.dots.size(); ++i) {
        if (std::abs(pill.dots[i].x - x) <
            std::abs(pill.dots[static_cast<std::size_t>(nearest)].x - x)) {
            nearest = static_cast<int>(i);
        }
    }
    return nearest;
}

float HomeLayout::scrollTarget(const ScrollRequest& request) const noexcept {
    const auto& [index, current, dx] = request;
    if (slots_ == 0) {
        return 0.0f;
    }
    const Rect rect = contentRect(std::min(index, slots_ - 1));
    const float viewport = viewportWidth_;
    const float most = maxScroll_;
    float left = rect.x;
    const float right = rect.right();
    if (dx == 0) {
        // iiSU hx2.L: with no direction, keep the cell inside the padding.
        if (left < current + paddingLeft_) {
            return clampTo(left - paddingLeft_, 0.0f, most);
        }
        if (right > current + viewport - paddingLeft_) {
            return clampTo(right - viewport + paddingLeft_, 0.0f, most);
        }
        return clampTo(current, 0.0f, most);
    }
    // iiSU hx2.w: keep a lead of clamp(1.85 pitch, 0.12 vp, 0.32 vp) in the direction of travel.
    const float pitch = cellWidth_ + gap_;
    const float span = right - left;
    float lead = clampTo(1.85f * pitch, 0.12f * viewport, 0.32f * viewport);
    if (span > pitch * 1.5f) {
        lead = std::max(lead, std::min(span * 0.42f, viewport * 0.42f));
    }
    lead = clampTo(lead, 0.0f, viewport * 0.5f);
    const float trailing = viewport - lead;
    const float base = clampTo(current, 0.0f, most);
    if (dx > 0 && right > base + trailing) {
        left = right - trailing;
    } else if (dx < 0 && left < base + lead) {
        left -= lead;
    } else if (left >= base) {
        left = right > base + viewport ? right - viewport : base;
    }
    return clampTo(left, 0.0f, most);
}

float HomeLayout::pageScroll(int page) const noexcept {
    // iiSU hx2.L: Paged offset is page x stride.
    return static_cast<float>(clampTo(page, 0, pageCount_ - 1)) * pageStride_;
}

float HomeLayout::compactness() const noexcept {
    // iiSU ys8.h: compactness from the short side in dp.
    return clampTo((520.0f - std::min(width_, height_) / dp_) / 160.0f, 0.0f, 1.0f);
}

float HomeLayout::pillHeight() const noexcept {
    // iiSU ys8.h: 25 dp, less on a small screen.
    return 25.0f * dp_ * (1.0f - 0.16f * compactness());
}

Rect HomeLayout::arrowRect(bool previous) const noexcept {
    // Vertically centred, in dp so that a dense screen's are as large and as far from its edge;
    // clear of a camera or rounded corners, as the page is (Paged's viewport is the safe area).
    const float arrowWidth = clampTo(arrowShare * width_, leastArrowDp * dp_, mostArrowDp * dp_);
    const float arrowHeight = arrowShape * arrowWidth;
    const float inset = arrowInsetDp * dp_;
    const float x =
        previous ? viewportX_ + inset : viewportX_ + viewportWidth_ - inset - arrowWidth;
    return Rect{x, height_ * 0.5f - arrowHeight * 0.5f, arrowWidth, arrowHeight};
}

PageArrows HomeLayout::pageArrows(int currentPage) const {
    // iiSU ys8.l: Paged with more than one page; each arrow only where a page lies that way.
    if (mode_ != ScrollMode::Paged || pageCount_ <= 1) {
        return {};
    }
    const int page = clampTo(currentPage, 0, pageCount_ - 1);
    PageArrows arrows;
    if (page > 0) {
        arrows.previous = arrowRect(true);
    }
    if (page < pageCount_ - 1) {
        arrows.next = arrowRect(false);
    }
    return arrows;
}

Rect HomeLayout::scrollTrack() const noexcept {
    if (mode_ != ScrollMode::Flow) {
        return {};
    }
    const float thickness = gpu2d::ui::scrollBarDp * dp_;
    // Centred in a row gap under the last row, clear of the bottom inset.
    const float foot = rowTop(rows_ - 1) + cellHeight_;
    const float top = std::min(foot + (gap_ - thickness) * 0.5f, bottomEdge_ - thickness * 2.0f);
    return Rect{viewportX_, top, viewportWidth_, thickness};
}

PagePill HomeLayout::pagePill(int currentPage) const {
    PagePill pill;
    // iiSU nx2.p: dots only in Paged mode with more than one page.
    if (mode_ != ScrollMode::Paged || pageCount_ <= 1) {
        return pill;
    }
    const float compact = compactness();
    const float scale = 1.0f - 0.16f * compact;
    const float padding = 9.0f * dp_ * scale;
    const float slot = 10.0f * dp_ * scale;
    const float spacing = 5.5f * dp_ * scale;
    const float height = pillHeight();
    const auto count = static_cast<float>(pageCount_);
    const float content = count * slot + (count - 1.0f) * spacing;
    const float widthPx =
        clampTo(padding * 2.0f + content, 38.0f * dp_, std::max(width_ - 16.0f * dp_, 38.0f * dp_));
    float top = clampTo((34.0f - 11.0f * compact) * dp_, 8.0f * dp_,
                        std::max(height_ - height - 8.0f * dp_, 8.0f * dp_));
    if (setPage_) {
        // Under the page, midway to the bottom bar, clear of the top bar's title.
        const float foot = rowTop(rows_ - 1) + cellHeight_;
        top = foot + (bottomEdge_ - foot - height) * 0.5f;
    }
    pill.body = Rect{(width_ - widthPx) * 0.5f, top, widthPx, height};
    // iiSU wf7.l: active radius 3.1 dp with a 5 dp halo, inactive 2.7 dp, all times the scale.
    pill.haloRadius = 5.0f * dp_ * scale;
    const float start = pill.body.x + (widthPx - content) * 0.5f + slot * 0.5f;
    for (int page = 0; page < pageCount_; ++page) {
        const bool active = page == currentPage;
        pill.dots.push_back(PageDot{start + static_cast<float>(page) * (slot + spacing),
                                    pill.body.centreY(), (active ? 3.1f : 2.7f) * dp_ * scale,
                                    active});
    }
    return pill;
}

} // namespace opensu::ui
