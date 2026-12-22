#include "home_grid.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <variant>

#include "hud.hpp"
#include "lucent/log.h"
#include "lucent/text.h"
#include "moment_text.hpp"
#include "progress_spinner.hpp"
#include "tile_geometry.hpp"

namespace opensu::ui {
namespace {

// navigation.md §5.3: a console's card sits 2 dp inside its slot in an XMB and a Carousel.
constexpr float railCardInsetDp = 2.0f;

// The touch rules of iiSU pb0.onTouchEvent, with Android's least fling speed (ViewConfiguration:
// 50 dp a second).
constexpr float minFlingDp = 50.0f;
/// A Paged drag flips past this share of a page, or on a fling past three slops.
constexpr float flipShare = 0.18f;
/// How long a Paged grid takes to settle on its page once let go.
constexpr float settleMs = 260.0f;

std::string gameCount(std::size_t games) {
    return lucent::text::counted(games, "game");
}

TileKind kindOf(const library::ShelfItem& item) noexcept {
    if (std::holds_alternative<library::Console>(item)) {
        return TileKind::Console;
    }
    if (std::holds_alternative<library::Launcher>(item)) {
        return TileKind::Launcher;
    }
    if (std::holds_alternative<library::Giveaways>(item)) {
        return TileKind::Giveaways;
    }
    if (std::holds_alternative<library::AddTile>(item)) {
        return TileKind::Add;
    }
    if (std::holds_alternative<library::FolderTile>(item)) {
        return TileKind::Folder;
    }
    return TileKind::Game;
}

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

/// What a tile stands for across a catalogue update: a game by its id, a folder by its key.
std::string shelfKey(const library::ShelfItem& item) {
    if (const auto* game = std::get_if<library::Game>(&item)) {
        return game->id;
    }
    if (std::holds_alternative<library::Giveaways>(item)) {
        return "giveaways";
    }
    if (const auto* add = std::get_if<library::AddTile>(&item)) {
        return "add:" + add->id;
    }
    const std::optional<library::Folder> folder = library::folderOf(item);
    return folder ? "folder:" + library::key(*folder) : std::string{};
}

std::pair<std::filesystem::path, std::filesystem::path> artPaths(const library::ShelfItem& item) {
    if (const auto* game = std::get_if<library::Game>(&item)) {
        return {game->artwork, game->artworkWide};
    }
    return {{}, {}};
}

bool intersectsCanvas(const Rect& rect, int width, int height) noexcept {
    // Scaled tiles grow past their cell, so the test is one tile wide on each side.
    return rect.right() + rect.width > 0.0f && rect.x - rect.width < static_cast<float>(width) &&
           rect.bottom() + rect.height > 0.0f && rect.y - rect.height < static_cast<float>(height);
}

} // namespace

HomeGrid::HomeGrid(config::HomeMode mode, InterfaceText& text, IconAtlas& icons,
                   gpu2d::ImageLoader& images)
    : artwork_{images}, consoleArt_{icons, images}, layout_{HomeLayoutInput{}},
      tilePainter_{icons, consoleArt_, text}, railPainter_{text, icons}, mode_{mode} {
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

HomeLayout HomeGrid::computeLayout() const {
    const theme::Home& home = tokens_.home;
    const bool set = home.columns > 0;
    return HomeLayout{HomeLayoutInput{
        .width = static_cast<float>(frame_.width),
        .height = static_cast<float>(frame_.height),
        .dp = frame_.dp,
        .items = tiles_.size(),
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

Tile HomeGrid::makeTile(library::ShelfItem item) const {
    Tile tile;
    fillTile(tile, std::move(item));
    return tile;
}

void HomeGrid::fillTile(Tile& tile, library::ShelfItem item) const {
    tile.item = std::move(item);
    tile.platform = platforms_.forItem(tile.item);
    tile.title.clear();
    tile.caption.clear();
    tile.logo.reset();
    tile.runner.reset();
    if (const std::optional<library::Folder> folder = library::folderOf(tile.item)) {
        tile.title = library::name(*folder);
    }
    if (const auto* console = std::get_if<library::Console>(&tile.item)) {
        tile.caption = gameCount(console->games);
    } else if (const auto* launcher = std::get_if<library::Launcher>(&tile.item)) {
        tile.caption = launcher->loading ? std::string{} : gameCount(launcher->games);
        if (launcher->source == library::Source::Remote) {
            tile.caption = !launcher->online           ? "Offline · " + gameCount(launcher->games)
                           : launcher->playing.empty() ? "Online · " + gameCount(launcher->games)
                                                       : "Playing " + launcher->playing;
        }
        tile.logo = launcher->source == library::Source::Own ? systemIcon(launcher->wine)
                                                             : iconFor(launcher->source);
    } else if (std::holds_alternative<library::Giveaways>(tile.item)) {
        tile.title = std::string{library::giveawaysName};
        tile.caption = "Free to keep";
    } else if (const auto* add = std::get_if<library::AddTile>(&tile.item)) {
        tile.title = add->name;
        tile.caption = add->caption;
    } else if (const auto* folder = std::get_if<library::FolderTile>(&tile.item)) {
        tile.caption = folder->folders == 0 ? gameCount(folder->games)
                                            : lucent::text::counted(folder->folders, "folder") +
                                                  " · " + gameCount(folder->games);
        tile.logo = folderIcon(folder->icon);
    } else {
        tile.runner = runnerMark(std::get<library::Game>(tile.item));
    }
}

void HomeGrid::setHeader(std::optional<library::ShelfItem> header) {
    if (header_) {
        artwork_.unload(*header_);
    }
    header_.reset();
    if (header) {
        header_ = makeTile(std::move(*header));
        header_->id = nextTileId_++;
    }
}

void HomeGrid::setShelf(std::vector<library::ShelfItem> items, std::size_t focus) {
    artwork_.beginShelf(tiles_, header_);
    tiles_.clear();
    tiles_.reserve(items.size());
    gameTiles_.clear();
    for (library::ShelfItem& item : items) {
        if (const auto* game = std::get_if<library::Game>(&item)) {
            gameTiles_.emplace(game->id, tiles_.size());
        }
        tiles_.push_back(makeTile(std::move(item)));
        tiles_.back().id = nextTileId_++;
    }
    relayout();
    const std::size_t start = std::min(focus, tiles_.empty() ? 0 : tiles_.size() - 1);
    focus_.reset(start, layout_.cellOf(start));
    page_ = layout_.mode() == ScrollMode::Paged ? layout_.pageOf(start) : 0;
    scroller_.snap(layout_.scrollTarget({start, 0.0f, 0}));
    railFocus_.snap(static_cast<float>(start));
    focusAt_ = now_;
    entrancePending_ = true;
}

void HomeGrid::updateShelf(std::vector<library::ShelfItem> items) {
    const bool first = tiles_.empty() && !items.empty();
    const std::string focused =
        focus_.index() < tiles_.size() ? shelfKey(tiles_[focus_.index()].item) : std::string{};
    std::unordered_map<std::string, std::size_t> before;
    for (std::size_t i = 0; i < tiles_.size(); ++i) {
        before.emplace(shelfKey(tiles_[i].item), i);
    }
    std::vector<Tile> next;
    next.reserve(items.size());
    std::vector<bool> carried(tiles_.size(), false);
    for (library::ShelfItem& item : items) {
        const std::string key = shelfKey(item);
        const auto found = before.find(key);
        if (found != before.end() && !carried[found->second]) {
            carried[found->second] = true;
            Tile& tile = tiles_[found->second];
            const auto art = artPaths(tile.item);
            fillTile(tile, std::move(item));
            if (artPaths(tile.item) != art) {
                artwork_.unload(tile);
            }
            next.push_back(std::move(tile));
        } else {
            next.push_back(makeTile(std::move(item)));
            next.back().id = nextTileId_++;
        }
    }
    for (std::size_t i = 0; i < tiles_.size(); ++i) {
        if (!carried[i]) {
            artwork_.unload(tiles_[i]);
        }
    }
    tiles_ = std::move(next);
    gameTiles_.clear();
    for (std::size_t i = 0; i < tiles_.size(); ++i) {
        if (const auto* game = std::get_if<library::Game>(&tiles_[i].item)) {
            gameTiles_.emplace(game->id, i);
        }
    }
    relayout();
    // A focused tile that went keeps its slot, so the focus goes to the tile now in it.
    std::size_t start = focus_.index();
    if (!focused.empty()) {
        const auto at = std::ranges::find_if(tiles_, [&focused](const Tile& tile) {
            return shelfKey(tile.item) == focused;
        });
        if (at != tiles_.end()) {
            start = static_cast<std::size_t>(at - tiles_.begin());
        }
    }
    if (start >= tiles_.size()) {
        start = tiles_.empty() ? 0 : tiles_.size() - 1;
    }
    focus_.reset(start, layout_.cellOf(start));
    page_ = layout_.mode() == ScrollMode::Paged ? layout_.pageOf(start) : 0;
    scroller_.snap(layout_.scrollTarget({start, 0.0f, 0}));
    railFocus_.snap(static_cast<float>(start));
    focusAt_ = now_;
    entrancePending_ = first;
}

SlotRange HomeGrid::artWindow() const {
    SlotRange window;
    if (presentation() == Presentation::Grid) {
        window = layout_.visibleSlots(scroll(), static_cast<float>(frame_.width),
                                      layout_.viewportWidth() * 0.5f);
    } else {
        const PlacedRail placed = placeRail(railInput());
        window = SlotRange{placed.first, placed.first + placed.rects.size()};
    }
    window.last = std::min(window.last, tiles_.size());
    window.first = std::min(window.first, window.last);
    return window;
}

void HomeGrid::useConsoleArt(std::shared_ptr<const artwork::ConsoleTheme> theme,
                             const std::vector<std::string>& systems) {
    consoleArt_.use(std::move(theme), systems);
    stillStale_ = true;
}

void HomeGrid::requestArtwork() {
    consoleArt_.request();
    artwork_.request(tiles_, header_, artWindow());
}

std::size_t HomeGrid::artworkPending() const {
    return artwork_.pending(tiles_, header_, artWindow()) + consoleArt_.pending();
}

std::size_t HomeGrid::loadedArtwork() const noexcept {
    return static_cast<std::size_t>(std::ranges::count_if(tiles_, [](const Tile& tile) {
        return tile.portrait.texture() != nullptr;
    }));
}

void HomeGrid::setArtwork(std::string_view gameId, const std::filesystem::path& artwork) {
    const auto found = gameTiles_.find(std::string{gameId});
    if (found == gameTiles_.end()) {
        return;
    }
    Tile& tile = tiles_[found->second];
    if (auto* game = std::get_if<library::Game>(&tile.item)) {
        game->artwork = artwork;
        artwork_.unload(tile);
    }
    tile.artDownloading = false;
}

void HomeGrid::setIcon(std::string_view gameId, const std::filesystem::path& icon) {
    const auto found = gameTiles_.find(std::string{gameId});
    if (found == gameTiles_.end()) {
        return;
    }
    Tile& tile = tiles_[found->second];
    if (auto* game = std::get_if<library::Game>(&tile.item)) {
        game->icon = icon;
        artwork_.unload(tile);
    }
}

void HomeGrid::setArtworkDownloading(const std::vector<std::string>& gameIds) {
    for (Tile& tile : tiles_) {
        tile.artDownloading = false;
    }
    for (const std::string& id : gameIds) {
        if (const auto found = gameTiles_.find(id); found != gameTiles_.end()) {
            tiles_[found->second].artDownloading = true;
        }
    }
}

std::vector<std::string> HomeGrid::downloadingOnScreen() const {
    std::vector<std::string> ids;
    const SlotRange window = artWindow();
    for (std::size_t index = window.first; index < window.last; ++index) {
        const auto* game = std::get_if<library::Game>(&tiles_[index].item);
        if (game != nullptr && tiles_[index].artDownloading) {
            ids.push_back(game->id);
        }
    }
    return ids;
}

void HomeGrid::artworkSettled(std::string_view gameId) {
    if (const auto found = gameTiles_.find(std::string{gameId}); found != gameTiles_.end()) {
        tiles_[found->second].artDownloading = false;
    }
}

void HomeGrid::artworkStarted(std::string_view gameId) {
    if (const auto found = gameTiles_.find(std::string{gameId}); found != gameTiles_.end()) {
        tiles_[found->second].artDownloading = true;
    }
}

bool HomeGrid::artworkDownloading(std::string_view gameId) const {
    const auto found = gameTiles_.find(std::string{gameId});
    return found != gameTiles_.end() && tiles_[found->second].artDownloading;
}

void HomeGrid::setSection(library::Section section) {
    section_ = section;
    relayout();
}

void HomeGrid::setLibraryMode(library::LibraryMode mode) {
    libraryMode_ = mode;
    entrancePending_ = true;
    railFocus_.snap(static_cast<float>(focus_.index()));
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
    // The rails fade in rather than rise (navigation.md §5.3).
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

bool HomeGrid::moveRail(gpu2d::ui::Direction direction) {
    using gpu2d::ui::Direction;
    const bool column = railRunsDown();
    int step = 0;
    if (column) {
        step = direction == Direction::Down ? 1 : (direction == Direction::Up ? -1 : 0);
    } else {
        step = direction == Direction::Right ? 1 : (direction == Direction::Left ? -1 : 0);
    }
    const auto last = static_cast<int>(tiles_.size()) - 1;
    const int next = std::clamp(static_cast<int>(focus_.index()) + step, 0, std::max(last, 0));
    if (step == 0 || next == static_cast<int>(focus_.index())) {
        return false;
    }
    const auto index = static_cast<std::size_t>(next);
    focus_.reset(index, layout_.cellOf(index));
    railFocus_.retarget(static_cast<float>(index));
    focusAt_ = now_;
    return true;
}

bool HomeGrid::move(gpu2d::ui::Direction direction) {
    using gpu2d::ui::Direction;
    if (presentation() != Presentation::Grid) {
        return moveRail(direction);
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
    // An XMB and a list run down the screen; the grid and the Carousel run across it.
    if (railRunsDown()) {
        return move(steps > 0 ? Direction::Down : Direction::Up);
    }
    return move(steps > 0 ? Direction::Right : Direction::Left);
}

bool HomeGrid::takesDrag(Point by) const {
    // An XMB and a list run down the screen; the grid and the Carousel run across it.
    const bool down = std::abs(by.y) > std::abs(by.x);
    return railRunsDown() ? down : !down;
}

float HomeGrid::railPitch() const {
    const std::vector<Rect> rects = placeRail(railInput()).rects;
    if (rects.size() < 2) {
        return 0.0f;
    }
    return railRunsDown() ? std::abs(rects[1].y - rects[0].y) : std::abs(rects[1].x - rects[0].x);
}

bool HomeGrid::drag(Point by) {
    using gpu2d::ui::Direction;
    if (presentation() != Presentation::Grid) {
        const bool xmb = railRunsDown();
        railDrag_ += xmb ? by.y : by.x;
        // A rail too short to measure steps a tile every few slops.
        const float pitch = std::max(railPitch(), 4.0f * frame_.slop);
        bool moved = false;
        // Dragging the rail one way brings the tiles from the other side to the focus.
        while (std::abs(railDrag_) >= pitch) {
            const bool forward = railDrag_ < 0.0f;
            railDrag_ += forward ? pitch : -pitch;
            const Direction along = xmb ? (forward ? Direction::Down : Direction::Up)
                                        : (forward ? Direction::Right : Direction::Left);
            moved = move(along) || moved;
        }
        return moved;
    }
    if (layout_.mode() == ScrollMode::Paged) {
        dragging_ = true;
        dragShift_ = std::clamp(dragShift_ + by.x, -layout_.pageStride(), layout_.pageStride());
        return false;
    }
    scroller_.snap(std::clamp(scroller_.offset() - by.x, 0.0f, layout_.maxScroll()));
    return false;
}

bool HomeGrid::release(Point velocity) {
    railDrag_ = 0.0f;
    if (presentation() != Presentation::Grid) {
        return false;
    }
    if (layout_.mode() == ScrollMode::Flow) {
        const float carried = velocity.x * frame_.flingSeconds;
        scroller_.retarget(std::clamp(scroller_.offset() - carried, 0.0f, layout_.maxScroll()));
        return false;
    }
    const float slop = frame_.slop;
    const float shift = dragShift_;
    const bool flung = std::abs(velocity.x) >= minFlingDp * frame_.fingerDp &&
                       std::abs(shift) >= 3.0f * slop && (velocity.x > 0.0f) == (shift > 0.0f);
    const bool far = std::abs(shift) >= std::max(flipShare * layout_.pageStride(), 2.0f * slop);
    bool moved = false;
    // A drag to the right brings the page before into view.
    if ((flung || far) && focusPage(page_ + (shift > 0.0f ? -1 : 1))) {
        dragShift_ = shift + (shift > 0.0f ? -layout_.pageStride() : layout_.pageStride());
        moved = true;
    }
    dragging_ = false;
    settleAt_ = now_;
    return moved;
}

std::optional<gpu2d::ui::CellGrid::Spot> HomeGrid::at(Point at) const {
    using Spot = gpu2d::ui::CellGrid::Spot;
    if (presentation() != Presentation::Grid) {
        const PlacedRail placed = placeRail(railInput());
        const std::size_t first = placed.first;
        // A list's row is pressed anywhere along it; a rail's tile only on its frame.
        const std::vector<Rect> slots =
            presentation() == Presentation::List ? placed.rects : railSlots(placed.rects, first);
        if (const std::optional<std::size_t> tile =
                railTileAt(slots, first, railFocus_.value(), at.x, at.y)) {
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
    const bool rail = presentation() != Presentation::Grid;
    if (index == focus_.index() || index >= (rail ? tiles_.size() : layout_.slotCount())) {
        return false;
    }
    const GridCell from = layout_.cellOf(focus_.index());
    const GridCell to = layout_.cellOf(index);
    focus_.reset(index, to);
    if (rail) {
        railFocus_.retarget(static_cast<float>(index));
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
    if (focus_.index() < tiles_.size()) {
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
    railFocus_.step(dt);
    if (layout_.mode() == ScrollMode::Flow) {
        scroller_.step(dt, layout_.cellWidth() + layout_.gap(), layout_.viewportWidth(),
                       ScrollMode::Flow);
    }
}

void HomeGrid::settle() {
    float remaining = std::max(motion::focusSettleMs - sinceMs(focusAt_), 0.0f);
    if (entranceAt_) {
        const float length = presentation() == Presentation::Grid
                                 ? motion::dominoDurationMs(entranceSpread_)
                                 : motion::railEntranceMs;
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
    railFocus_.snap(static_cast<float>(focus_.index()));
}

const library::Game* HomeGrid::focusedGame() const {
    if (focus_.index() >= tiles_.size()) {
        return nullptr;
    }
    return std::get_if<library::Game>(&tiles_[focus_.index()].item);
}

const Tile* HomeGrid::focusedTile() const {
    return focus_.index() < tiles_.size() ? &tiles_[focus_.index()] : nullptr;
}

const library::ShelfItem* HomeGrid::focusedItem() const {
    const Tile* tile = focusedTile();
    return tile == nullptr ? nullptr : &tile->item;
}

std::optional<library::Folder> HomeGrid::focusedFolder() const {
    if (focus_.index() >= tiles_.size()) {
        return std::nullopt;
    }
    return library::folderOf(tiles_[focus_.index()].item);
}

std::string HomeGrid::focusedTitle() const {
    if (const library::Game* game = focusedGame()) {
        return game->title;
    }
    if (const std::optional<library::Folder> folder = focusedFolder()) {
        return library::name(*folder);
    }
    if (focusedGiveaways()) {
        return std::string{library::giveawaysName};
    }
    if (const library::AddTile* add = focusedAdd()) {
        return add->name;
    }
    return {};
}

bool HomeGrid::focusedGiveaways() const {
    return focus_.index() < tiles_.size() &&
           std::holds_alternative<library::Giveaways>(tiles_[focus_.index()].item);
}

const library::AddTile* HomeGrid::focusedAdd() const {
    return focus_.index() < tiles_.size()
               ? std::get_if<library::AddTile>(&tiles_[focus_.index()].item)
               : nullptr;
}

std::string HomeGrid::focusedHeading() const {
    if (tiles_.empty()) {
        // The spinner says the library is loading; no words with it.
        return libraryLoading_ ? std::string{} : "Nothing here yet";
    }
    std::string title = focusedTitle();
    if (const library::Game* game = focusedGame()) {
        if (const std::string where = whereElse(*game); !where.empty()) {
            title += " \xC2\xB7 " + where;
        }
    }
    return title;
}

std::string HomeGrid::pillTitle() const {
    return presentation() == Presentation::Grid ? focusedHeading() : std::string{};
}

void HomeGrid::fillContent(TileVisual& visual, const Tile& tile) const {
    visual.art = tile.art();
    visual.icon = tile.icon.texture();
    visual.platform = tile.platform;
    const auto* launcher = std::get_if<library::Launcher>(&tile.item);
    visual.loading = tile.awaitingArt() || (launcher != nullptr && launcher->loading &&
                                            launcher->source != library::Source::Remote);
    if (const auto* game = std::get_if<library::Game>(&tile.item)) {
        visual.title = game->title;
        if (tile.runner) {
            visual.runner = tile.runner->icon;
            visual.runnerPicture = tile.runnerPicture.texture();
            visual.runnerLetters = tile.runner->letters;
            visual.runnerRemote = tile.runner->remote;
        }
        visual.greyed = !game->installed;
        visual.update = game->updateAvailable || game->updateOnCopy;
        visual.playing = library::runsOnItsHost(*game);
        if (game->source == library::Source::Rom) {
            visual.console = game->sourceId;
        }
    } else {
        if (const auto* console = std::get_if<library::Console>(&tile.item)) {
            visual.console = console->system;
        }
        visual.title = tile.title;
        visual.caption = tile.caption;
        visual.logo = tile.logo;
        visual.kind = kindOf(tile.item);
    }
}

TileVisual HomeGrid::visualFor(std::size_t slot, const Rect& rect) const {
    const bool grid = presentation() == Presentation::Grid;
    TileVisual visual;
    visual.rect = rect;
    visual.cell = grid ? std::min(layout_.cellWidth(), layout_.cellHeight())
                       : std::min(rect.width, rect.height);
    visual.placeholder = slot >= tiles_.size();
    visual.dark = chromeDark(tokens_.palette);
    // An empty grid's one slot is a placeholder tile and takes focus.
    visual.focused = slot == focus_.index();
    // iiSU w70: the focus scale is the grid's; an XMB holds its focused tile at 1.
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
        const float distance = std::round(std::abs(static_cast<float>(slot) - railFocus_.value()));
        visual.alpha = railAlpha(static_cast<int>(distance));
    }
    visual.selectionRing = grid;
    // Clocks only where they are drawn, so a still tile's visual stays the same.
    if (visual.focused && visual.selectionRing) {
        visual.ringDegrees = motion::ringAngleDegrees(nowMs());
    }
    if (!visual.placeholder) {
        fillContent(visual, tiles_[slot]);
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
    if (tiles_.empty()) {
        if (libraryLoading_) {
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

float HomeGrid::aspectOf(const Tile& tile) const noexcept {
    const gpu2d::Texture* art = tile.art();
    return art != nullptr && art->height() > 0
               ? static_cast<float>(art->width()) / static_cast<float>(art->height())
               : 1.0f;
}

RailInput HomeGrid::railInput() const {
    return RailInput{.width = static_cast<float>(frame_.width),
                     .height = static_cast<float>(frame_.height),
                     .count = tiles_.size(),
                     .aspect =
                         [this](std::size_t index) {
                             return aspectOf(tiles_[index]);
                         },
                     .focus = railFocus_.value(),
                     .iconLevel = iconSize_,
                     .dp = frame_.dp,
                     .topInset = frame_.topInset,
                     .bottomInset = frame_.bottomInset,
                     .leftInset = frame_.leftInset,
                     .rightInset = frame_.rightInset};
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
    lines.emplace_back(game->installed ? "Installed" : "Not installed");
    return lines;
}

bool HomeGrid::railRunsDown() const noexcept {
    return presentation() == Presentation::Xmb || presentation() == Presentation::List;
}

HomeGrid::PlacedRail HomeGrid::placeRail(const RailInput& input) const {
    switch (presentation()) {
    case Presentation::Xmb: {
        const XmbLayout column{input};
        return PlacedRail{column.first(), column.rects(), column.scrollTrack()};
    }
    case Presentation::List: {
        const ListLayout list{input};
        return PlacedRail{list.first(), list.rects(), list.scrollTrack()};
    }
    case Presentation::Grid:
    case Presentation::Carousel:
        break;
    }
    const CarouselLayout row{input};
    return PlacedRail{row.first(), row.rects(), row.scrollTrack()};
}

void HomeGrid::drawList(gpu2d::ui::Painter& painter) {
    Canvas& canvas = painter.canvas;
    const ListLayout list{railInput()};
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
        const Tile& tile = tiles_[slot];
        TileVisual visual = visualFor(slot, outerForContent(ListLayout::artOf(rows[i])));
        visual.focused = false;
        const RailStyle style{dark, visual.alpha};
        railPainter_.paintListRow(canvas,
                                  ListRow{.row = rows[i],
                                          .title = titleOf(tile),
                                          .note = noteOf(tile),
                                          .focused = slot == focus_.index(),
                                          .dp = list.dp()},
                                  style);
        tilePainter_.paint(canvas, visual);
    }
    canvas.popClip();
    if (tiles_.empty()) {
        return;
    }
    const auto last = static_cast<float>(tiles_.size() - 1);
    gpu2d::ui::paintScrollBar(painter, onCanvas(list.scrollTrack()),
                              gpu2d::ui::ScrollSpan{1.0f, railFocus_.value(), last});
    const std::size_t focused = std::min(focus_.index(), tiles_.size() - 1);
    const Tile& tile = tiles_[focused];
    const Rect& pane = list.details();
    const float side = std::min(pane.width, pane.height * 0.55f);
    TileVisual art = visualFor(focused, outerForContent(Rect{pane.x, pane.y, side, side}));
    art.selectionRing = false;
    art.scale = 1.0f;
    tilePainter_.paint(canvas, art);
    railPainter_.paintDetails(canvas,
                              ListDetails{.pane = pane,
                                          .top = pane.y + side + (16.0f * list.dp()),
                                          .title = titleOf(tile),
                                          .lines = detailsOf(tile),
                                          .dp = list.dp()},
                              RailStyle{dark, railAlpha(0)});
}

Rect HomeGrid::railSlot(const Tile& tile, const Rect& rect) const noexcept {
    // The frame's edge is what fills a slot, not the chrome around it.
    const float inset =
        std::holds_alternative<library::Game>(tile.item) ? 0.0f : railCardInsetDp * frame_.dp;
    return outerForContent(Rect{rect.x + inset, rect.y + inset,
                                std::max(rect.width - 2.0f * inset, 0.0f),
                                std::max(rect.height - 2.0f * inset, 0.0f)});
}

float HomeGrid::railAlpha(int distance) const noexcept {
    return entranceAt_
               ? motion::railEntranceAlpha(motion::RailEntrance{sinceMs(*entranceAt_), distance})
               : 1.0f;
}

std::vector<Rect> HomeGrid::railSlots(const std::vector<Rect>& rects, std::size_t first) const {
    std::vector<Rect> slots;
    slots.reserve(rects.size());
    for (std::size_t i = 0; i < rects.size(); ++i) {
        slots.push_back(railSlot(tiles_[first + i], rects[i]));
    }
    return slots;
}

void HomeGrid::drawLibraryLoading(Canvas& canvas, float cell) const {
    // The spinner alone, sized as a tile's, in the middle of the space between the bars.
    const float width = static_cast<float>(frame_.width) - frame_.leftInset - frame_.rightInset;
    const float height = static_cast<float>(frame_.height) - frame_.topInset - frame_.bottomInset;
    const Rect box{frame_.leftInset + (width - cell) * 0.5f,
                   frame_.topInset + (height - cell) * 0.5f, cell, cell};
    drawCoverLoading(canvas, box, 1.0f, nowMs() / 1000.0);
}

Rect HomeGrid::railLoadingSlot() const {
    RailInput input = railInput();
    input.count = 1;
    input.aspect = [](std::size_t) {
        return 1.0f;
    };
    input.focus = 0.0f;
    const std::vector<Rect> rects = placeRail(input).rects;
    if (rects.empty()) {
        return Rect{};
    }
    return outerForContent(presentation() == Presentation::List ? ListLayout::artOf(rects.front())
                                                                : rects.front());
}

void HomeGrid::drawRail(gpu2d::ui::Painter& painter) {
    Canvas& canvas = painter.canvas;
    if (showsLibraryLoading()) {
        const Rect slot = railLoadingSlot();
        drawLibraryLoading(canvas, std::min(slot.width, slot.height));
        return;
    }
    if (presentation() == Presentation::List) {
        drawList(painter);
        return;
    }
    const bool xmb = presentation() == Presentation::Xmb;
    const RailInput input = railInput();
    const XmbLayout column{input};
    const CarouselLayout row{input};
    const std::size_t first = xmb ? column.first() : row.first();
    const std::vector<Rect> rects = railSlots(xmb ? column.rects() : row.rects(), first);
    // The tiles nearest the focus are drawn last, the focused one over its neighbours.
    std::vector<std::size_t> order(rects.size());
    for (std::size_t i = 0; i < order.size(); ++i) {
        order[i] = i;
    }
    const float focus = railFocus_.value() - static_cast<float>(first);
    std::ranges::sort(order, [focus](std::size_t a, std::size_t b) {
        return std::abs(static_cast<float>(a) - focus) > std::abs(static_cast<float>(b) - focus);
    });
    for (const std::size_t slot : order) {
        if (intersectsCanvas(rects[slot], frame_.width, frame_.height)) {
            tilePainter_.paint(canvas, visualFor(first + slot, rects[slot]));
        }
    }
    if (tiles_.empty()) {
        return;
    }
    const auto last = static_cast<float>(tiles_.size() - 1);
    gpu2d::ui::paintScrollBar(painter, onCanvas(xmb ? column.scrollTrack() : row.scrollTrack()),
                              gpu2d::ui::ScrollSpan{1.0f, railFocus_.value(), last});
    const std::size_t focused = std::min(focus_.index(), tiles_.size() - 1);
    const std::string title = focusedHeading();
    const RailStyle style{chromeDark(tokens_.palette), railAlpha(1)};
    if (!xmb) {
        railPainter_.paintTitle(canvas, row, title, style);
        if (header_) {
            railPainter_.paintRowMarker(canvas, row, style);
        }
        return;
    }
    railPainter_.paintTitle(canvas, column, title, style);
    const RailStyle columnStyle{style.dark, railAlpha(0)};
    if (header_) {
        TileVisual card;
        card.rect = outerForContent(column.headerCard());
        card.cell = column.headerCard().width;
        card.dark = style.dark;
        card.selectionRing = false;
        card.alpha = columnStyle.alpha;
        fillContent(card, *header_);
        tilePainter_.paint(canvas, card);
        railPainter_.paintColumnMarker(canvas, column, columnStyle);
        return;
    }
    Focused source;
    source.platform = tiles_[focused].platform;
    if (const auto* console = std::get_if<library::Console>(&tiles_[focused].item)) {
        source.key = console->system;
    }
    railPainter_.paintColumn(canvas, column, source, columnStyle);
}

void HomeGrid::print(gpu2d::ui::PrintContext& context) const {
    context.out.add(context.now);
}

void HomeGrid::paint(gpu2d::ui::Painter& painter, const gpu2d::Rect& /*frame*/) {
    Canvas& canvas = painter.canvas;
    if (presentation() != Presentation::Grid) {
        drawRail(painter);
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
