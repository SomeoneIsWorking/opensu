#include "home_grid.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <variant>

#include "hud.hpp"
#include "lucent/log.h"
#include "moment_text.hpp"
#include "progress_spinner.hpp"
#include "tile_content.hpp"
#include "tile_geometry.hpp"

namespace opensu::ui {
namespace {

// The touch rules of iiSU pb0.onTouchEvent, with Android's least fling speed (ViewConfiguration:
// 50 dp a second).
constexpr float minFlingDp = 50.0f;
/// A Paged drag flips past this share of a page, or on a fling past three slops.
constexpr float flipShare = 0.18f;
/// How long a Paged grid takes to settle on its page once let go.
constexpr float settleMs = 260.0f;

/// A set page's tiles past this shape take landscape covers.
constexpr float leastLandscape = 1.25f;

std::optional<DenseCells> denseCellsOf(config::HomeMode mode) noexcept {
    switch (mode) {
    case config::HomeMode::Dense:
        return denseCells;
    case config::HomeMode::Covers:
        return coverCells;
    case config::HomeMode::Standard:
    case config::HomeMode::Pages:
    case config::HomeMode::List:
        break;
    }
    return std::nullopt;
}

ScrollMode scrollModeFor(config::HomeMode mode) noexcept {
    return mode == config::HomeMode::Pages ? ScrollMode::Paged : ScrollMode::Flow;
}

bool intersectsCanvas(const Rect& rect, int width, int height) noexcept {
    // Scaled tiles grow past their cell, so the test is one tile wide on each side.
    return rect.right() + rect.width > 0.0f && rect.x - rect.width < static_cast<float>(width) &&
           rect.bottom() + rect.height > 0.0f && rect.y - rect.height < static_cast<float>(height);
}

} // namespace

HomeGrid::HomeGrid(config::HomeMode mode, const ShelfTiles& shelf, InterfaceText& text,
                   IconAtlas& icons, ConsoleArt& consoleArt)
    : HomeStyle{shelf}, layout_{HomeLayoutInput{}}, tilePainter_{icons, consoleArt, text},
      listPainter_{text}, mode_{mode} {
}

void HomeGrid::setFrame(const Frame& frame) {
    frame_ = frame;
    relayout();
}

void HomeGrid::setTheme(const theme::InterfaceTheme& tokens) {
    tokens_ = tokens;
    tilePainter_.setTheme(tokens);
    stillStale_ = true;
    relayout();
}

artwork::CoverShape HomeGrid::coverShape() const {
    const float shape = tokens_.home.columns > 0 ? tokens_.tiles.aspect : 1.0f;
    return shape > leastLandscape ? artwork::CoverShape::Landscape : artwork::CoverShape::Square;
}

HomeLayout HomeGrid::computeLayout() const {
    const theme::Home& home = tokens_.home;
    const bool set = home.columns > 0;
    return HomeLayout{HomeLayoutInput{
        .width = static_cast<float>(frame_.width),
        .height = static_cast<float>(frame_.height),
        .dp = frame_.dp,
        .items = tiles().size(),
        .mode = scrollModeFor(mode_),
        .rows = set ? home.rows : gridViewport.rows,
        .topInset = frame_.topInset,
        .bottomInset = frame_.bottomInset,
        .leftInset = frame_.leftInset,
        .rightInset = frame_.rightInset,
        .iconLevel = iconSize_,
        .dense = denseCellsOf(mode_),
        .page = set ? std::optional{SetPage{home.columns, tokens_.tiles.aspect, home.fillRows}}
                    : std::nullopt,
    }};
}

float HomeGrid::sinceMs(Clock::time_point then) const noexcept {
    return std::chrono::duration<float, std::milli>(now_ - then).count();
}

double HomeGrid::nowMs() const noexcept {
    return std::chrono::duration<double, std::milli>(now_.time_since_epoch()).count();
}

float HomeGrid::scroll() const noexcept {
    // iiSU nx2.I: Paged draws straight at the page offset; a flip is instant.
    if (layout_.mode() == ScrollMode::Paged) {
        return layout_.pageScroll(page_) - pageShift();
    }
    return scroller_.offset();
}

float HomeGrid::pageShift() const noexcept {
    if (dragging_) {
        return dragShift_;
    }
    const float t = std::clamp(sinceMs(settleAt_) / settleMs, 0.0f, 1.0f);
    return dragShift_ * (1.0f - static_cast<float>(motion::fastOutSlowIn(t)));
}

void HomeGrid::shelfSet(std::size_t focus) {
    relayout();
    const std::size_t start = std::min(focus, tiles().empty() ? 0 : tiles().size() - 1);
    restFocus(start);
    entrancePending_ = true;
}

void HomeGrid::shelfUpdated(std::size_t focus, bool first) {
    relayout();
    restFocus(focus);
    entrancePending_ = first;
}

void HomeGrid::restFocus(std::size_t index) {
    focus_.reset(index, layout_.cellOf(index));
    page_ = layout_.mode() == ScrollMode::Paged ? layout_.pageOf(index) : 0;
    scroller_.snap(layout_.scrollTarget({index, 0.0f, 0}));
    listFocus_.snap(static_cast<float>(index));
    focusAt_ = now_;
}

TileWindow HomeGrid::artWindow() const {
    SlotRange window;
    if (presentation() == Presentation::Grid) {
        window = layout_.visibleSlots(scroll(), static_cast<float>(frame_.width),
                                      layout_.viewportWidth() * 0.5f);
    } else {
        const ListLayout list = listLayout();
        window = SlotRange{list.first(), list.first() + list.rects().size()};
    }
    window.last = std::min(window.last, tiles().size());
    window.first = std::min(window.first, window.last);
    return {window};
}

void HomeGrid::setSection(const library::Tab& tab) {
    section_ = tab.section;
    relayout();
}

void HomeGrid::setIconSize(int level) {
    iconSize_ = clampIconLevel(level);
    relayout();
}

void HomeGrid::setHomeMode(config::HomeMode mode) {
    if (mode != mode_) {
        mode_ = mode;
        relayout();
    }
}

void HomeGrid::relayout() {
    layout_ = computeLayout();
    page_ = std::clamp(page_, 0, layout_.pageCount() - 1);
    if (focus_.index() >= layout_.slotCount()) {
        focus_.reset(0, layout_.cellOf(0));
    }
    if (layout_.mode() == ScrollMode::Paged) {
        page_ = layout_.pageOf(focus_.index());
        return;
    }
    scroller_.snap(layout_.scrollTarget({focus_.index(), scroller_.target(), 0}));
}

void HomeGrid::focusOn(std::size_t index, int dx) {
    focusAt_ = now_;
    if (layout_.mode() == ScrollMode::Paged) {
        const int page = layout_.pageOf(index);
        if (layout_.setPage() && page != page_) {
            // A set page slides in from where the last one stood.
            dragShift_ = pageShift() + layout_.pageScroll(page) - layout_.pageScroll(page_);
            settleAt_ = now_;
        }
        page_ = page;
        return;
    }
    scroller_.retarget(layout_.scrollTarget({index, scroller_.target(), dx}));
}

void HomeGrid::startEntrance() {
    // The list fades in rather than rises.
    if (presentation() != Presentation::Grid) {
        entranceAt_ = now_;
        entranceFirstStep_ = 0;
        entranceSpread_ = 0;
        return;
    }
    if (entranceAt_ && sinceMs(*entranceAt_) < motion::dominoDedupeMs) {
        return;
    }
    bool any = false;
    int first = 0;
    int last = 0;
    const SlotRange seen = layout_.visibleSlots(scroll(), static_cast<float>(frame_.width));
    for (std::size_t slot = seen.first; slot < seen.last; ++slot) {
        if (!intersectsCanvas(layout_.canvasRect(slot, scroll()), frame_.width, frame_.height)) {
            continue;
        }
        const int step = motion::dominoStep(layout_.cellOf(slot));
        first = any ? std::min(first, step) : step;
        last = any ? std::max(last, step) : step;
        any = true;
    }
    if (!any) {
        entranceAt_.reset();
        return;
    }
    entranceAt_ = now_;
    entranceFirstStep_ = first;
    entranceSpread_ = last - first;
    lucent::debug("ui", "grid entrance over {} steps, {} ms", entranceSpread_ + 1,
                  motion::dominoDurationMs(entranceSpread_));
}

bool HomeGrid::moveList(gpu2d::ui::Direction direction) {
    using gpu2d::ui::Direction;
    const int step = direction == Direction::Down ? 1 : (direction == Direction::Up ? -1 : 0);
    const auto last = static_cast<int>(tiles().size()) - 1;
    const int next = std::clamp(static_cast<int>(focus_.index()) + step, 0, std::max(last, 0));
    if (step == 0 || next == static_cast<int>(focus_.index())) {
        return false;
    }
    const auto index = static_cast<std::size_t>(next);
    focus_.reset(index, layout_.cellOf(index));
    listFocus_.retarget(static_cast<float>(index));
    focusAt_ = now_;
    return true;
}

bool HomeGrid::move(gpu2d::ui::Direction direction) {
    using gpu2d::ui::Direction;
    if (presentation() != Presentation::Grid) {
        return moveList(direction);
    }
    const int dx = direction == Direction::Right ? 1 : (direction == Direction::Left ? -1 : 0);
    if (!focus_.move(direction, FocusGrid::of(layout_))) {
        // Off a set page's edge the next page takes the focus, in the row nearest the one left.
        return layout_.setPage() && dx != 0 && atPageEdge(dx) && focusPage(page_ + dx);
    }
    focusOn(focus_.index(), dx);
    return true;
}

bool HomeGrid::focus(std::size_t index) {
    return focusTile(index);
}

bool HomeGrid::turn(std::size_t page) {
    return focusPage(static_cast<int>(page));
}

bool HomeGrid::step(int steps) {
    using gpu2d::ui::Direction;
    if (layout_.mode() == ScrollMode::Paged && presentation() == Presentation::Grid) {
        return focusPage(page_ + steps);
    }
    // The list runs down the screen, the grid across it.
    if (presentation() == Presentation::List) {
        return move(steps > 0 ? Direction::Down : Direction::Up);
    }
    return move(steps > 0 ? Direction::Right : Direction::Left);
}

bool HomeGrid::takesDrag(Point by) const {
    // The list runs down the screen, the grid across it.
    const bool down = std::abs(by.y) > std::abs(by.x);
    return presentation() == Presentation::List ? down : !down;
}

bool HomeGrid::drag(Point by) {
    using gpu2d::ui::Direction;
    if (presentation() != Presentation::Grid) {
        listDrag_ += by.y;
        // Rows of a few slops at least, however small they are drawn.
        const float pitch = std::max(listLayout().pitch(), 4.0f * frame_.slop);
        bool moved = false;
        // Dragging the list one way brings the rows from the other side to the focus.
        while (std::abs(listDrag_) >= pitch) {
            const bool forward = listDrag_ < 0.0f;
            listDrag_ += forward ? pitch : -pitch;
            moved = move(forward ? Direction::Down : Direction::Up) || moved;
        }
        return moved;
    }
    if (layout_.mode() == ScrollMode::Paged) {
        if (!dragging_) {
            // Taken up where the page stands, which may still be sliding in.
            dragShift_ = pageShift();
            dragged_ = 0.0f;
            dragging_ = true;
        }
        dragged_ += by.x;
        dragShift_ = std::clamp(dragShift_ + by.x, -layout_.pageStride(), layout_.pageStride());
        return false;
    }
    scroller_.snap(std::clamp(scroller_.offset() - by.x, 0.0f, layout_.maxScroll()));
    return false;
}

bool HomeGrid::release(Point velocity) {
    listDrag_ = 0.0f;
    if (presentation() != Presentation::Grid) {
        return false;
    }
    if (layout_.mode() == ScrollMode::Flow) {
        const float carried = velocity.x * frame_.flingSeconds;
        scroller_.retarget(std::clamp(scroller_.offset() - carried, 0.0f, layout_.maxScroll()));
        return false;
    }
    if (!dragging_) {
        return false;
    }
    // The finger's own way decides, not where a page still sliding in stands.
    const float slop = frame_.slop;
    const float shift = dragShift_;
    const bool fast = std::abs(velocity.x) >= minFlingDp * frame_.fingerDp;
    const bool onward = (velocity.x > 0.0f) == (dragged_ > 0.0f);
    const bool flung = fast && onward && std::abs(dragged_) >= 3.0f * slop;
    const bool far = (!fast || onward) &&
                     std::abs(dragged_) >= std::max(flipShare * layout_.pageStride(), 2.0f * slop);
    bool moved = false;
    // A drag to the right brings the page before into view.
    if ((flung || far) && focusPage(page_ + (dragged_ > 0.0f ? -1 : 1))) {
        dragShift_ = shift + (dragged_ > 0.0f ? -layout_.pageStride() : layout_.pageStride());
        moved = true;
    }
    dragging_ = false;
    settleAt_ = now_;
    return moved;
}

std::optional<gpu2d::ui::CellGrid::Spot> HomeGrid::at(Point at) const {
    using Spot = gpu2d::ui::CellGrid::Spot;
    if (presentation() != Presentation::Grid) {
        if (const std::optional<std::size_t> tile = listLayout().rowAt(at.x, at.y)) {
            return Spot{Spot::Kind::Cell, *tile};
        }
        return std::nullopt;
    }
    if (const std::optional<int> page = layout_.pageAt(page_, at.x, at.y)) {
        return Spot{Spot::Kind::Page, static_cast<std::size_t>(std::max(*page, 0))};
    }
    if (const std::optional<std::size_t> slot = layout_.slotAt(scroll(), at.x, at.y)) {
        return Spot{Spot::Kind::Cell, *slot};
    }
    return std::nullopt;
}

bool HomeGrid::focusTile(std::size_t index) {
    const bool list = presentation() == Presentation::List;
    if (index == focus_.index() || index >= (list ? tiles().size() : layout_.slotCount())) {
        return false;
    }
    const GridCell from = layout_.cellOf(focus_.index());
    const GridCell to = layout_.cellOf(index);
    focus_.reset(index, to);
    if (list) {
        listFocus_.retarget(static_cast<float>(index));
        focusAt_ = now_;
    } else {
        focusOn(index, to.left > from.left ? 1 : (to.left < from.left ? -1 : 0));
    }
    return true;
}

bool HomeGrid::focusPage(int page) {
    if (layout_.mode() != ScrollMode::Paged || page == page_ || page < 0 ||
        page >= layout_.pageCount()) {
        return false;
    }
    return focusTile(layout_.slotOnPage(page, focus_.rememberedRow(), page < page_));
}

bool HomeGrid::atPageEdge(int dx) const {
    const GridCell cell = layout_.cellOf(focus_.index());
    return dx > 0 ? cell.left == layout_.columns() - 1 : cell.left == 0;
}

void HomeGrid::pressFocused() {
    if (focus_.index() < tiles().size()) {
        pressAt_ = now_;
        pressIndex_ = focus_.index();
    }
}

void HomeGrid::tick(Clock::time_point now) {
    const float dt = std::chrono::duration<float, std::milli>(now - lastTick_).count();
    lastTick_ = now;
    now_ = now;
    if (entrancePending_) {
        entrancePending_ = false;
        startEntrance();
    }
    listFocus_.step(dt);
    if (layout_.mode() == ScrollMode::Flow) {
        scroller_.step(dt,
                       {.pitch = layout_.cellWidth() + layout_.gap(),
                        .viewport = layout_.viewportWidth(),
                        .dp = frame_.dp},
                       ScrollMode::Flow);
    }
}

void HomeGrid::settle() {
    float remaining = std::max(motion::focusSettleMs - sinceMs(focusAt_), 0.0f);
    if (entranceAt_) {
        const float length = presentation() == Presentation::Grid
                                 ? motion::dominoDurationMs(entranceSpread_)
                                 : motion::listEntranceMs;
        remaining = std::max(remaining, length - sinceMs(*entranceAt_));
    }
    if (pressAt_) {
        remaining = std::max(remaining, motion::pulseMs - sinceMs(*pressAt_));
    }
    if (!dragging_ && dragShift_ != 0.0f) {
        remaining = std::max(remaining, settleMs - sinceMs(settleAt_));
    }
    now_ += std::chrono::duration_cast<Clock::duration>(
        std::chrono::duration<float, std::milli>{remaining});
    lastTick_ = now_;
    scroller_.snap(scroller_.target());
    listFocus_.snap(static_cast<float>(focus_.index()));
}

std::string HomeGrid::pillTitle() const {
    return presentation() == Presentation::Grid ? focusedHeading() : std::string{};
}

TileVisual HomeGrid::visualFor(std::size_t slot, const Rect& rect) const {
    const bool grid = presentation() == Presentation::Grid;
    TileVisual visual;
    visual.rect = rect;
    visual.cell = grid ? std::min(layout_.cellWidth(), layout_.cellHeight())
                       : std::min(rect.width, rect.height);
    visual.dp = frame_.dp;
    visual.placeholder = slot >= tiles().size();
    visual.dark = chromeDark(tokens_.palette);
    // An empty grid's one slot is a placeholder tile and takes focus.
    visual.focused = slot == focus_.index();
    // iiSU w70: the focus scale is the grid's; the list holds its tiles at 1.
    if (visual.focused && grid) {
        visual.scale = tokens_.tiles.grow > 1.0f
                           ? motion::growScale(sinceMs(focusAt_), tokens_.tiles.grow)
                           : motion::focusScale(sinceMs(focusAt_));
    }
    if (pressAt_ && slot == pressIndex_) {
        visual.scale *= motion::pulseScale(sinceMs(*pressAt_));
    }
    if (entranceAt_ && grid) {
        const int step = motion::dominoStep(layout_.cellOf(slot)) - entranceFirstStep_;
        const motion::Entrance entrance = motion::domino(sinceMs(*entranceAt_), step);
        visual.scale *= entrance.scale;
        visual.alpha = entrance.alpha;
    } else if (entranceAt_) {
        const float distance = std::round(std::abs(static_cast<float>(slot) - listFocus_.value()));
        visual.alpha = listAlpha(static_cast<int>(distance));
    }
    visual.selectionRing = grid;
    // Clocks only where they are drawn, so a still tile's visual stays the same.
    if (visual.focused && visual.selectionRing) {
        visual.ringDegrees = motion::ringAngleDegrees(nowMs());
    }
    if (!visual.placeholder) {
        showTile(visual, tiles()[slot]);
    }
    if (visual.loading) {
        visual.seconds = nowMs() / 1000.0;
    }
    return visual;
}

void HomeGrid::drawGrid(Canvas& canvas, Colour ring) {
    // iiSU nx2.d: unfocused tiles first, the focused tile last, over its neighbours.
    const SlotRange seen = layout_.visibleSlots(scroll(), static_cast<float>(frame_.width));
    const std::size_t focused = focus_.index();
    // Everything but the focused tile is drawn into a kept layer, again only when it changed: the
    // focused tile's ring turns every frame, the rest mostly stand still.
    std::vector<TileVisual> still;
    for (const Rect& well : layout_.emptyCells(scroll())) {
        TileVisual visual;
        visual.rect = well;
        visual.cell = std::min(well.width, well.height);
        visual.dp = frame_.dp;
        visual.placeholder = true;
        visual.dark = chromeDark(tokens_.palette);
        still.push_back(visual);
    }
    for (std::size_t slot = seen.first; slot < seen.last; ++slot) {
        if (slot == focused) {
            continue;
        }
        const TileVisual visual = visualFor(slot, layout_.canvasRect(slot, scroll()));
        if (intersectsCanvas(visual.rect, frame_.width, frame_.height)) {
            still.push_back(visual);
        }
    }
    std::uint64_t print = still.size();
    for (const TileVisual& visual : still) {
        print = print * 0x100000001b3ULL ^ visual.fingerprint();
    }
    const bool stale = stillStale_;
    canvas.layer(still_, stale || print != stillPrint_, [this, &canvas, &still] {
        for (const TileVisual& visual : still) {
            tilePainter_.paint(canvas, visual);
        }
    });
    stillPrint_ = print;
    stillStale_ = false;
    if (tiles().empty()) {
        if (shelf().showsLibraryLoading()) {
            drawLibraryLoading(canvas, std::min(layout_.cellWidth(), layout_.cellHeight()));
        }
        return;
    }
    TileVisual visual = visualFor(focused, layout_.canvasRect(focused, scroll()));
    if (tokenOf(ring) != tokens_.palette.focusRing) {
        visual.outline = ring;
    }
    if (!intersectsCanvas(visual.rect, frame_.width, frame_.height)) {
        return;
    }
    // The body is kept like the still tiles; only the ring around it is drawn every frame.
    TileVisual body = visual;
    body.ringDegrees = 0.0f;
    const std::uint64_t bodyPrint = body.fingerprint();
    tilePainter_.paintRing(canvas, visual, false);
    canvas.layer(focusedBody_, stale || bodyPrint != focusedPrint_, [this, &canvas, &body] {
        tilePainter_.paintBody(canvas, body);
    });
    tilePainter_.paintRing(canvas, visual, true);
    focusedPrint_ = bodyPrint;
}

ListLayout HomeGrid::listLayout() const {
    return ListLayout{ListInput{.width = static_cast<float>(frame_.width),
                                .height = static_cast<float>(frame_.height),
                                .count = tiles().size(),
                                .focus = listFocus_.value(),
                                .iconLevel = iconSize_,
                                .dp = frame_.dp,
                                .topInset = frame_.topInset,
                                .bottomInset = frame_.bottomInset,
                                .leftInset = frame_.leftInset,
                                .rightInset = frame_.rightInset}};
}

std::string HomeGrid::titleOf(const Tile& tile) {
    if (const auto* game = std::get_if<library::Game>(&tile.item)) {
        return game->title;
    }
    return tile.title;
}

std::string HomeGrid::noteOf(const Tile& tile) {
    const auto* game = std::get_if<library::Game>(&tile.item);
    if (game == nullptr) {
        return tile.caption;
    }
    std::string note{library::label(game->source)};
    if (const std::string where = whereElse(*game); !where.empty()) {
        note += " \xC2\xB7 " + where;
    }
    return note;
}

std::vector<std::string> HomeGrid::detailsOf(const Tile& tile) {
    const auto* game = std::get_if<library::Game>(&tile.item);
    if (game == nullptr) {
        return tile.caption.empty() ? std::vector<std::string>{}
                                    : std::vector<std::string>{tile.caption};
    }
    std::vector<std::string> lines{noteOf(tile)};
    lines.push_back(game->lastPlayed ? "Last played " + momentText(*game->lastPlayed)
                                     : std::string{"Not played yet"});
    lines.push_back(library::installText(*game));
    return lines;
}

void HomeGrid::drawList(gpu2d::ui::Painter& painter) {
    Canvas& canvas = painter.canvas;
    const ListLayout list = listLayout();
    if (shelf().showsLibraryLoading()) {
        const Rect tile =
            outerForContent(Rect{0.0f, 0.0f, list.rowHeight(), list.rowHeight()}, list.dp());
        drawLibraryLoading(canvas, tile.height);
        return;
    }
    const bool dark = chromeDark(tokens_.palette);
    const std::vector<Rect>& rows = list.rects();
    // A row's focus band and art reach a little past it, so the cut leaves them room.
    const float bleed = 8.0f * list.dp();
    const Rect& column = list.column();
    canvas.pushClip(
        onCanvas(Rect{column.x - bleed, column.y, column.width + 2.0f * bleed, column.height}));
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const std::size_t slot = list.first() + i;
        if (!intersectsCanvas(rows[i], frame_.width, frame_.height)) {
            continue;
        }
        const Tile& tile = tiles()[slot];
        TileVisual visual = visualFor(slot, outerForContent(ListLayout::artOf(rows[i]), list.dp()));
        visual.focused = false;
        const ListStyle style{dark, visual.alpha};
        listPainter_.paintRow(canvas,
                              ListRow{.row = rows[i],
                                      .title = titleOf(tile),
                                      .note = noteOf(tile),
                                      .focused = slot == focus_.index(),
                                      .dp = list.dp()},
                              style);
        tilePainter_.paint(canvas, visual);
    }
    canvas.popClip();
    if (tiles().empty()) {
        return;
    }
    const auto last = static_cast<float>(tiles().size() - 1);
    gpu2d::ui::paintScrollBar(painter, onCanvas(list.scrollTrack()),
                              gpu2d::ui::ScrollSpan{1.0f, listFocus_.value(), last});
    const std::size_t focused = std::min(focus_.index(), tiles().size() - 1);
    const Tile& tile = tiles()[focused];
    const Rect& pane = list.details();
    const float side = std::min(pane.width, pane.height * 0.55f);
    TileVisual art =
        visualFor(focused, outerForContent(Rect{pane.x, pane.y, side, side}, list.dp()));
    art.selectionRing = false;
    art.scale = 1.0f;
    tilePainter_.paint(canvas, art);
    listPainter_.paintDetails(canvas,
                              ListDetails{.pane = pane,
                                          .top = pane.y + side + (16.0f * list.dp()),
                                          .title = titleOf(tile),
                                          .lines = detailsOf(tile),
                                          .dp = list.dp()},
                              ListStyle{dark, listAlpha(0)});
}

float HomeGrid::listAlpha(int distance) const noexcept {
    return entranceAt_
               ? motion::listEntranceAlpha(motion::ListEntrance{sinceMs(*entranceAt_), distance})
               : 1.0f;
}

void HomeGrid::drawLibraryLoading(Canvas& canvas, float cell) const {
    // The spinner alone, sized as a tile's, in the middle of the space between the bars.
    const float width = static_cast<float>(frame_.width) - frame_.leftInset - frame_.rightInset;
    const float height = static_cast<float>(frame_.height) - frame_.topInset - frame_.bottomInset;
    const Rect box{frame_.leftInset + (width - cell) * 0.5f,
                   frame_.topInset + (height - cell) * 0.5f, cell, cell};
    drawCoverLoading(canvas, box, 1.0f, nowMs() / 1000.0);
}

void HomeGrid::print(gpu2d::ui::PrintContext& context) const {
    context.out.add(context.now);
}

void HomeGrid::paint(gpu2d::ui::Painter& painter, const gpu2d::Rect& /*frame*/) {
    Canvas& canvas = painter.canvas;
    if (presentation() == Presentation::List) {
        drawList(painter);
        return;
    }
    drawGrid(canvas, painter.theme.colours.focusRing);
    gpu2d::ui::paintScrollBar(
        painter, onCanvas(layout_.scrollTrack()),
        gpu2d::ui::ScrollSpan{layout_.viewportWidth(), scroll(), layout_.maxScroll()});
    if (pageControls_) {
        pillPainter_.paint(canvas, layout_.pagePill(page_), frame_.dp,
                           PagePillPainter::Look{.dark = chromeDark(tokens_.palette),
                                                 .active = painter.theme.colours.accentInk});
        arrowPainter_.paint(canvas, layout_.pageArrows(page_), chromeDark(tokens_.palette));
    }
}

} // namespace opensu::ui
