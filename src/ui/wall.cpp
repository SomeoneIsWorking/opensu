#include "wall.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <variant>

#include "gpu2d/ui/text_fit.hpp"

#include "control_mark.hpp"
#include "progress_spinner.hpp"
#include "round_shape.hpp"
#include "showcase_words.hpp"

namespace opensu::ui {
namespace {

using Kind = HomeStyle::Press::Kind;

// Lengths in the layout's units, as drawn at 1280 x 800.
constexpr float titleInset = 12.0f;
constexpr float lineEnd = 16.0f;
constexpr float lineGap = 18.0f;
constexpr float titleSize = 20.0f;
constexpr float lineSize = 14.0f;
constexpr float searchMark = 16.0f;
constexpr float markGap = 6.0f;
constexpr float batterySize = 24.0f;
constexpr float statusGap = 12.0f;
constexpr float controlPad = 9.0f;
constexpr float controlHeight = 30.0f;
constexpr float coverRadius = 8.0f;
constexpr float shadowDrop = 18.0f;
constexpr float shadowBlur = 20.0f;
constexpr float captionTop = 26.0f;
constexpr float captionSide = 10.0f;
constexpr float captionBottom = 9.0f;
constexpr float nameSize = 15.0f;
constexpr float playedSize = 11.0f;
constexpr float spinnerSize = 60.0f;
constexpr float messageWidth = 560.0f;

constexpr float countShare = 0.60f;
constexpr float controlShare = 0.80f;
constexpr float focusFill = 0.20f;
constexpr float shadowShare = 0.67f;
constexpr float captionShade = 0.87f;
constexpr float playedShare = 0.80f;
/// The covers under the open sidebar.
constexpr float openScrim = 0.35f;
constexpr std::size_t captionLines = 2;

/// What stands under a game's name: what is in its way, else when it was played.
std::string captionOf(const Tile& tile) {
    const std::vector<ShowcaseFact> facts = showcaseFacts(tile, std::chrono::system_clock::now());
    if (facts.empty()) {
        return {};
    }
    return facts.back().tone == ShowcaseFact::Tone::Notice ? facts.back().text : facts.front().text;
}

} // namespace

Wall::Wall(const ShelfTiles& shelf, gpu2d::ui::Typesetter& text, IconAtlas& icons,
           ConsoleArt& consoleArt, gpu2d::ImageLoader& images)
    : HomeStyle{shelf}, text_{text}, icons_{icons}, covers_{icons, consoleArt, text}, art_{images},
      sidebar_{text, icons, consoleArt} {
}

void Wall::setIconSize(int level) {
    const int kept = clampIconLevel(level);
    if (kept != iconLevel_) {
        iconLevel_ = kept;
        relayout();
        restOn(focus_);
    }
}

void Wall::setFrame(const Frame& frame) {
    frame_ = frame;
    relayout();
    restOn(focus_);
}

void Wall::setTheme(const theme::InterfaceTheme& tokens) {
    covers_.setTheme(tokens);
    recolour(tokens.palette);
}

void Wall::setCoverBehind(config::CoverBehind behind) {
    covers_.setCoverBehind(behind);
    ++revision_;
}

void Wall::recolour(const theme::Palette& palette) {
    colours_ = nightColours(palette);
    ++revision_;
}

void Wall::setSection(const library::Tab& tab) {
    if (tab != tab_) {
        tab_ = tab;
        placesChanged();
    }
}

void Wall::setTabs(const std::vector<DockTab>& tabs) {
    if (tabs != tabs_) {
        tabs_ = tabs;
        placesChanged();
    }
}

void Wall::setPlaces(const Places& places) {
    if (places != places_) {
        places_ = places;
        placesChanged();
    }
}

void Wall::placesChanged() {
    std::vector<WallPlace> all = wallPlaces(tabs_, places_, touch_.touching);
    std::string shown = wallPlaceShown(all, tab_, places_);
    sidebar_.setPlaces(std::move(all), std::move(shown));
    ++revision_;
}

void Wall::setTrail(const Trail& trail) {
    std::optional<WallTitle> title = wallTitle(trail);
    if (!title) {
        return;
    }
    const bool searching = std::ranges::find(trail, CrumbKind::Search, &Crumb::kind) != trail.end();
    if (*title != title_ || searching != searching_) {
        title_ = std::move(*title);
        searching_ = searching;
        ++revision_;
    }
}

void Wall::setStatus(const Status& status) {
    if (status != status_) {
        status_ = status;
        ++revision_;
    }
}

void Wall::setTouch(const Touch& touch) {
    if (touch == touch_) {
        return;
    }
    touch_ = touch;
    placesChanged();
    const std::vector<LineControl> all = controls();
    if (std::ranges::find(all, control_) == all.end()) {
        control_ = LineControl::Search;
    }
}

void Wall::relayout() {
    layout_ = WallLayout{{.width = static_cast<float>(frame_.width),
                          .height = static_cast<float>(frame_.height),
                          .dp = frame_.dp,
                          .left = frame_.leftInset,
                          .top = frame_.safeTop,
                          .right = frame_.rightInset,
                          .bottom = frame_.safeBottom,
                          .iconLevel = iconLevel_,
                          .count = tiles().size()}};
    sidebar_.setFrame({.height = static_cast<float>(frame_.height),
                       .left = frame_.leftInset,
                       .top = frame_.safeTop,
                       .bottom = frame_.safeBottom,
                       .unit = layout_.unit(),
                       .narrow = layout_.narrow()});
    art_.setPlaces({.art = Rect{0.0f, 0.0f, static_cast<float>(frame_.width),
                                static_cast<float>(frame_.height)},
                    .blurred = true});
    const auto games =
        static_cast<std::size_t>(std::ranges::count_if(tiles(), [](const Tile& tile) {
            return std::holds_alternative<library::Game>(tile.item);
        }));
    count_ = games == 0 ? std::string{} : groupedCount(games);
    ++revision_;
}

void Wall::restOn(std::size_t index) {
    focus_ = tiles().empty() ? 0 : std::min(index, tiles().size() - 1);
    before_ = focus_;
    focusAt_ = {};
    scroll_.snap(layout_.keepInView(layout_.rowOf(focus_), scroll_.target()));
}

void Wall::shelfSet(std::size_t focus) {
    relayout();
    art_.refresh();
    enter(Zone::Tiles);
    scroll_.snap(0.0f);
    restOn(focus);
}

void Wall::shelfUpdated(std::size_t focus, bool /*first*/) {
    relayout();
    art_.refresh();
    restOn(focus);
}

TileWindow Wall::artWindow() const {
    const SlotRange near = layout_.inView(scroll_.value(), 1);
    return near.size() == 0 ? TileWindow{} : TileWindow{near};
}

void Wall::focusOn(std::size_t index, bool still) {
    if (index != focus_) {
        before_ = focus_;
        focus_ = index;
        focusAt_ = now_;
    }
    if (!still) {
        scroll_.retarget(layout_.keepInView(layout_.rowOf(focus_), scroll_.target()));
    }
}

void Wall::enter(Zone zone) {
    zone_ = zone;
    if (zone == Zone::Sidebar) {
        sidebar_.enter();
    } else {
        sidebar_.leave();
    }
    if (zone == Zone::Line) {
        scroll_.retarget(0.0f);
    }
}

bool Wall::focusTile(std::size_t index) {
    if (index >= tiles().size() || (index == focus_ && zone_ == Zone::Tiles)) {
        return false;
    }
    enter(Zone::Tiles);
    focusOn(index, false);
    return true;
}

std::vector<Wall::LineControl> Wall::controls() const {
    std::vector<LineControl> out;
    if (touch_.touching && touch_.back) {
        out.push_back(LineControl::Back);
    }
    if (layout_.narrow()) {
        out.push_back(LineControl::Sidebar);
    }
    out.push_back(LineControl::Search);
    out.push_back(LineControl::Sort);
    return out;
}

bool Wall::move(gpu2d::ui::Direction direction) {
    using gpu2d::ui::Direction;
    const std::size_t count = tiles().size();
    if (zone_ == Zone::Sidebar) {
        if (direction == Direction::Right) {
            enter(Zone::Tiles);
            focusOn(focus_, false);
            return true;
        }
        return direction != Direction::Left && sidebar_.move(direction == Direction::Down ? 1 : -1);
    }
    if (zone_ == Zone::Line) {
        const std::vector<LineControl> all = controls();
        const auto at = std::ranges::find(all, control_);
        switch (direction) {
        case Direction::Left:
            if (at == all.begin()) {
                enter(Zone::Sidebar);
            } else {
                control_ = *std::prev(at);
            }
            return true;
        case Direction::Right:
            if (at == all.end() || std::next(at) == all.end()) {
                return false;
            }
            control_ = *std::next(at);
            return true;
        case Direction::Down:
            if (count == 0) {
                return false;
            }
            enter(Zone::Tiles);
            focusOn(focus_, false);
            return true;
        case Direction::Up:
            return false;
        }
        return false;
    }
    const std::size_t columns = layout_.columns();
    switch (direction) {
    case Direction::Left:
        if (focus_ % columns == 0) {
            enter(Zone::Sidebar);
        } else {
            focusOn(focus_ - 1, false);
        }
        return true;
    case Direction::Right:
        if (focus_ % columns + 1 == columns || focus_ + 1 >= count) {
            return false;
        }
        focusOn(focus_ + 1, false);
        return true;
    case Direction::Up:
        if (focus_ < columns) {
            enter(Zone::Line);
        } else {
            focusOn(focus_ - columns, false);
        }
        return true;
    case Direction::Down:
        if (layout_.rowOf(focus_) + 1 >= layout_.rows()) {
            return false;
        }
        focusOn(std::min(focus_ + columns, count - 1), false);
        return true;
    }
    return false;
}

bool Wall::focus(std::size_t index) {
    const std::size_t count = tiles().size();
    if (index < count) {
        if (index == focus_ && zone_ == Zone::Tiles) {
            return false;
        }
        if (zone_ == Zone::Sidebar) {
            closedAt_ = now_;
        }
        enter(Zone::Tiles);
        // The covers stay under the pointer.
        focusOn(index, true);
        return true;
    }
    const std::vector<LineControl> all = controls();
    const std::size_t past = index - count;
    if (past < all.size()) {
        if (zone_ == Zone::Line && control_ == all[past]) {
            return false;
        }
        enter(Zone::Line);
        control_ = all[past];
        return true;
    }
    const bool moved = sidebar_.focus(past - all.size());
    zone_ = Zone::Sidebar;
    return moved;
}

bool Wall::step(int steps) {
    if (zone_ == Zone::Sidebar) {
        return sidebar_.move(steps > 0 ? 1 : -1);
    }
    if (tiles().empty()) {
        return false;
    }
    enter(Zone::Tiles);
    const std::size_t row = layout_.rowOf(focus_);
    if (steps > 0 ? row + 1 >= layout_.rows() : row == 0) {
        return false;
    }
    return move(steps > 0 ? gpu2d::ui::Direction::Down : gpu2d::ui::Direction::Up);
}

bool Wall::atPlaceTop() const {
    const bool folder = tab_.section != library::Section::Folder && !places_.open.empty() &&
                        sidebar_.focused() != nullptr &&
                        sidebar_.focused()->press.kind == Kind::Folder;
    return !searching_ && places_.open.size() == (folder ? 1U : 0U);
}

HomeStyle::Press Wall::pressed() const {
    if (zone_ == Zone::Sidebar) {
        const WallPlace* place = sidebar_.focused();
        // The place shown already only takes the focus back to its covers.
        const bool there = sidebar_.focusedIsShown() && atPlaceTop();
        return place == nullptr || there ? Press{Kind::Nothing} : place->press;
    }
    if (zone_ == Zone::Line) {
        switch (control_) {
        case LineControl::Back:
            return {Kind::Back};
        case LineControl::Sidebar:
            return {Kind::Nothing};
        case LineControl::Search:
            return {Kind::Search};
        case LineControl::Sort:
            return {Kind::Sort};
        }
    }
    // A finger's press beside the open sidebar closes it and no more.
    const bool closing = touch_.touching && closedAt_ == now_;
    return {tiles().empty() || closing ? Kind::Nothing : Kind::Tile};
}

void Wall::pressFocused() {
    if (zone_ == Zone::Sidebar) {
        const WallPlace* place = sidebar_.focused();
        if (place != nullptr && place->group) {
            sidebar_.toggleGroup();
            ++revision_;
        } else {
            enter(Zone::Tiles);
        }
    } else if (zone_ == Zone::Line) {
        if (control_ == LineControl::Sidebar) {
            enter(Zone::Sidebar);
        }
    } else if (!tiles().empty() && closedAt_ != now_) {
        pressAt_ = now_;
        focusOn(focus_, false);
    }
}

bool Wall::back() {
    if (zone_ == Zone::Tiles) {
        return false;
    }
    enter(Zone::Tiles);
    return true;
}

void Wall::holdAt(Point at) {
    if (!holdsSidebar_) {
        holdsSidebar_ = sidebar_.covers(at);
    }
}

bool Wall::takesDrag(Point by) const {
    return std::abs(by.y) >= std::abs(by.x);
}

bool Wall::drag(Point by) {
    if (holdsSidebar_.value_or(false)) {
        sidebar_.drag(by.y);
    } else {
        scroll_.snap(
            std::clamp(scroll_.value() - by.y / layout_.pitch(), 0.0f, layout_.mostScroll()));
    }
    return false;
}

bool Wall::release(Point velocity) {
    const float thrown = velocity.y * frame_.flingSeconds;
    if (std::exchange(holdsSidebar_, std::nullopt).value_or(false)) {
        sidebar_.release(thrown);
    } else {
        scroll_.retarget(
            std::clamp(scroll_.value() - thrown / layout_.pitch(), 0.0f, layout_.mostScroll()));
    }
    return false;
}

std::optional<gpu2d::ui::CellGrid::Spot> Wall::at(Point at) const {
    using Spot = gpu2d::ui::CellGrid::Spot;
    const std::vector<Placed> controls = line().controls;
    std::size_t index = tiles().size();
    if (sidebar_.covers(at)) {
        const std::optional<std::size_t> place = sidebar_.at(at);
        return place ? std::optional{Spot{Spot::Kind::Cell, index + controls.size() + *place}}
                     : std::nullopt;
    }
    for (const Placed& each : controls) {
        if (each.hit.contains(at.x, at.y)) {
            return Spot{Spot::Kind::Cell, index};
        }
        ++index;
    }
    const std::optional<std::size_t> tile = layout_.at(at.x, at.y, scroll_.value());
    return tile ? std::optional{Spot{Spot::Kind::Cell, *tile}} : std::nullopt;
}

float Wall::sinceMs(Clock::time_point then) const noexcept {
    return std::chrono::duration<float, std::milli>(now_ - then).count();
}

double Wall::seconds() const noexcept {
    return std::chrono::duration<double>(now_.time_since_epoch()).count();
}

void Wall::tick(Clock::time_point now) {
    const float dt = std::chrono::duration<float, std::milli>(now - lastTick_).count();
    lastTick_ = now;
    now_ = now;
    scroll_.step(dt);
    sidebar_.step(dt);
    if (pressAt_ && sinceMs(*pressAt_) >= motion::pulseMs) {
        pressAt_.reset();
    }
    const auto tileAt = [this](std::size_t index) {
        return index < tiles().size() ? &tiles()[index] : nullptr;
    };
    art_.follow(focusedTile(), {tileAt(focus_ + 1), focus_ == 0 ? nullptr : tileAt(focus_ - 1)},
                now);
}

void Wall::settle() {
    pressAt_.reset();
    focusAt_ = {};
    scroll_.snap(scroll_.target());
    sidebar_.settle();
    art_.settle();
    ++revision_;
}

bool Wall::animating() const {
    if (!scroll_.settled() || sidebar_.moving() || pressAt_ || art_.moving(now_) ||
        sinceMs(focusAt_) < motion::growMs || shelf().showsLibraryLoading()) {
        return true;
    }
    return std::ranges::any_of(artWindow(), [this](const SlotRange& run) {
        return std::any_of(tiles().begin() + static_cast<std::ptrdiff_t>(run.first),
                           tiles().begin() + static_cast<std::ptrdiff_t>(run.last),
                           [](const Tile& tile) {
                               return tile.awaitingArt();
                           });
    });
}

void Wall::print(gpu2d::ui::PrintContext& context) const {
    context.out.add(revision_);
    context.out.add(focus_);
    context.out.add(zone_);
    context.out.add(control_);
    context.out.add(scroll_.value());
    context.out.add(sidebar_.openness());
    context.out.add(sidebar_.scroll());
    if (const WallPlace* place = sidebar_.focused()) {
        context.out.add(std::string_view{place->id});
    }
    if (animating()) {
        context.out.add(now_);
    }
}

float Wall::grown(std::size_t index) const noexcept {
    const float t = motion::growScale(sinceMs(focusAt_), 2.0f) - 1.0f;
    if (index == focus_) {
        return t;
    }
    return index == before_ ? 1.0f - t : 0.0f;
}

StatusLine Wall::statusLine() const {
    const float unit = layout_.unit();
    return StatusLine{.size = lineSize * unit,
                      .battery = batterySize * unit,
                      .gap = statusGap * unit,
                      .percent = !layout_.narrow()};
}

Wall::Line Wall::line() const {
    const float unit = layout_.unit();
    const float y = layout_.lineY(scroll_.value());
    const float size = lineSize * unit;
    const float height = WallLayout::lineHeight * unit;
    Line out;
    out.statusX = static_cast<float>(frame_.width) - frame_.rightInset - lineEnd * unit -
                  statusLine().width(text_, status_);
    const auto place = [&](LineControl control, std::string label, float x, float width) {
        const float reach = lineGap * 0.5f * unit;
        out.controls.push_back(
            Placed{.control = control,
                   .label = std::move(label),
                   .rect = Rect{x, y - height * 0.5f, width, height},
                   .hit = Rect{x - reach, y - height * 0.5f, width + 2.0f * reach, height}});
    };
    float left = layout_.left() + titleInset * unit;
    float right = out.statusX - lineGap * unit;
    const bool marks = layout_.narrow();
    for (const LineControl control : controls()) {
        switch (control) {
        case LineControl::Back:
        case LineControl::Sidebar:
            place(control, {}, left, titleSize * unit);
            left += (titleSize + lineGap) * unit;
            break;
        case LineControl::Search: {
            // Laid from the right, the sort first.
            const std::string sort = marks ? std::string{} : places_.sort;
            const std::string search = marks ? std::string{} : std::string{"Search"};
            const float sortWidth = marks ? searchMark * unit : text_.measure(sort, size);
            const float searchWidth =
                marks ? searchMark * unit
                      : (searchMark + markGap) * unit + text_.measure(search, size);
            const float sortX = right - sortWidth;
            const float searchX = sortX - lineGap * unit - searchWidth;
            place(LineControl::Search, search, searchX, searchWidth);
            place(LineControl::Sort, sort, sortX, sortWidth);
            right = searchX - lineGap * unit;
            break;
        }
        case LineControl::Sort:
            break;
        }
    }
    out.titleX = left;
    out.titleRoom = std::max(right - left, 0.0f);
    return out;
}

void Wall::words(Canvas& canvas, std::string_view text, Point start, float size,
                 Colour colour) const {
    text_.draw(canvas, text, Point{start.x, start.y - text_.lineHeight(size) * 0.5f}, size, colour);
}

void Wall::paint(gpu2d::ui::Painter& painter, const gpu2d::Rect& /*frame*/) {
    Canvas& canvas = painter.canvas;
    const float alpha = painter.alpha;
    const gpu2d::Rect window{0.0f, 0.0f, static_cast<float>(frame_.width),
                             static_cast<float>(frame_.height)};
    canvas.fillRect(window, withAlpha(colours_.ground, alpha));
    art_.paintGround(canvas, alpha, now_);
    paintLine(canvas, alpha);
    if (tiles().empty()) {
        paintEmpty(canvas, alpha);
    } else {
        paintCovers(canvas, alpha);
    }
    if (sidebar_.openness() > 0.0f) {
        canvas.fillRect(window, withAlpha(black, alpha * openScrim * sidebar_.openness()));
    }
    sidebar_.paint(canvas, colours_, alpha);
}

void Wall::paintLine(Canvas& canvas, float alpha) const {
    const float unit = layout_.unit();
    const float y = layout_.lineY(scroll_.value());
    if (y + WallLayout::lineHeight * 0.5f * unit <= 0.0f) {
        return;
    }
    const Line at = line();
    const float size = titleSize * unit;
    const float small = lineSize * unit;
    const std::string more =
        count_ + (count_.empty() || title_.filter.empty() ? "" : " · ") + title_.filter;
    const float moreWidth = more.empty() ? 0.0f : text_.measure(more, small) + lineGap * unit;
    // The place's name keeps its room before the count does.
    const float nameWidth = text_.measure(title_.place, size);
    const bool both = nameWidth + moreWidth <= at.titleRoom;
    const std::string name = gpu2d::ui::fitted(text_, title_.place, at.titleRoom, size);
    words(canvas, name, Point{at.titleX, y}, size, withAlpha(white, alpha));
    if (both && !more.empty()) {
        words(canvas, more, Point{at.titleX + nameWidth + lineGap * unit, y}, small,
              withAlpha(white, alpha * countShare));
    }
    for (const Placed& each : at.controls) {
        paintControl(canvas, each, alpha);
    }
    statusLine().paint(canvas, text_, status_, Point{at.statusX, y}, withAlpha(white, alpha));
}

void Wall::paintControl(Canvas& canvas, const Placed& placed, float alpha) const {
    const float unit = layout_.unit();
    const Rect& rect = placed.rect;
    const bool focused = zone_ == Zone::Line && placed.control == control_;
    if (focused) {
        const gpu2d::Rect pill{rect.x - controlPad * unit,
                               rect.centreY() - controlHeight * 0.5f * unit,
                               rect.width + 2.0f * controlPad * unit, controlHeight * unit};
        canvas.fillRoundRect(pill, pill.height * 0.5f, withAlpha(white, alpha * focusFill));
    }
    const Colour ink = withAlpha(white, alpha * (focused ? 1.0f : controlShare));
    const float size = lineSize * unit;
    switch (placed.control) {
    case LineControl::Back:
        paintIconMark(canvas, icons_, Icon::Back, Point{rect.centreX(), rect.centreY()},
                      titleSize * unit, ink);
        break;
    case LineControl::Sidebar:
        paintMenuLines(canvas, Point{rect.centreX(), rect.centreY()}, titleSize * unit, ink);
        break;
    case LineControl::Search:
        paintIconMark(canvas, icons_, Icon::Search,
                      Point{rect.x + searchMark * 0.5f * unit, rect.centreY()}, searchMark * unit,
                      ink);
        words(canvas, placed.label, Point{rect.x + (searchMark + markGap) * unit, rect.centreY()},
              size, ink);
        break;
    case LineControl::Sort:
        if (placed.label.empty()) {
            paintIconMark(canvas, icons_, Icon::QuickSliders, Point{rect.centreX(), rect.centreY()},
                          searchMark * unit, ink);
        } else {
            words(canvas, placed.label, Point{rect.x, rect.centreY()}, size, ink);
        }
        break;
    }
}

void Wall::paintCovers(Canvas& canvas, float alpha) {
    const float radius = coverRadius * layout_.unit();
    const SlotRange seen = layout_.inView(scroll_.value());
    const auto paintAt = [&](std::size_t index, float grownBy) {
        const Rect cover = layout_.cover(index, scroll_.value());
        covers_.paint(canvas, tiles()[index],
                      {.shape = {grownBy > 0.0f ? layout_.focused(cover, grownBy) : cover, radius},
                       .alpha = alpha,
                       .ground = colours_.ground,
                       .seconds = seconds()});
    };
    const bool shrinking = before_ != focus_ && seen.contains(before_) && grown(before_) > 0.0f;
    for (std::size_t index = seen.first; index < seen.last; ++index) {
        if (index != focus_ && !(shrinking && index == before_)) {
            paintAt(index, 0.0f);
        }
    }
    if (shrinking) {
        paintAt(before_, grown(before_));
    }
    // Last, so its outline and shadow lie over its neighbours.
    if (seen.contains(focus_)) {
        paintFocused(canvas, alpha);
    }
}

void Wall::paintFocused(Canvas& canvas, float alpha) {
    const float unit = layout_.unit();
    const float by = grown(focus_);
    Rect rect = layout_.focused(layout_.cover(focus_, scroll_.value()), by);
    if (pressAt_) {
        const float pulse = motion::pulseScale(sinceMs(*pressAt_));
        rect = Rect{rect.centreX() - rect.width * pulse * 0.5f,
                    rect.centreY() - rect.height * pulse * 0.5f, rect.width * pulse,
                    rect.height * pulse};
    }
    const RoundRect shape{rect, coverRadius * unit};
    RoundRect shadow = shape;
    shadow.rect.y += shadowDrop * unit;
    fillSoft(canvas, shadow, shadowBlur * unit, [share = alpha * by * shadowShare](Point, float) {
        return withAlpha(black, share);
    });
    const Tile& tile = tiles()[focus_];
    covers_.paint(
        canvas, tile,
        {.shape = shape, .alpha = alpha, .ground = colours_.ground, .seconds = seconds()});
    if (std::holds_alternative<library::Game>(tile.item)) {
        paintCaption(canvas, tile, shape, alpha * by);
    }
    if (zone_ != Zone::Tiles) {
        return;
    }
    const auto ring = [&](float from, float width, Colour colour) {
        const RoundRect outer = shape.grown(from + width);
        canvas.strokeRoundRect(onCanvas(outer.rect), outer.radius, width, withAlpha(colour, alpha));
    };
    ring(0.0f, WallLayout::innerRing * unit, white);
    ring(WallLayout::innerRing * unit, WallLayout::outerRing * unit, colours_.accentEnd);
}

void Wall::paintCaption(Canvas& canvas, const Tile& tile, const RoundRect& shape,
                        float alpha) const {
    const float unit = layout_.unit();
    const Rect& cover = shape.rect;
    const float size = nameSize * unit;
    const float small = playedSize * unit;
    const float room = cover.width - 2.0f * captionSide * unit;
    std::vector<std::string> lines =
        gpu2d::ui::wrapped(text_, std::get<library::Game>(tile.item).title, room, size);
    if (lines.size() > captionLines) {
        lines.resize(captionLines);
        lines.back() = gpu2d::ui::fitted(text_, lines.back() + "\xE2\x80\xA6", room, size);
    }
    const float nameLine = text_.lineHeight(size);
    const float playedLine = text_.lineHeight(small);
    const float height = std::min((captionTop + captionBottom) * unit + playedLine +
                                      nameLine * static_cast<float>(lines.size()),
                                  cover.height);
    const Rect foot{cover.x, cover.bottom() - height, cover.width, height};
    canvas.fillRoundRect(onCanvas(foot), shape.radius,
                         gpu2d::Gradient{withAlpha(black, 0.0f),
                                         withAlpha(black, alpha * captionShade),
                                         Point{0.0f, foot.y}, Point{0.0f, foot.bottom()}});
    const float x = cover.x + captionSide * unit;
    float y = cover.bottom() - captionBottom * unit - playedLine;
    words(canvas, gpu2d::ui::fitted(text_, captionOf(tile), room, small),
          Point{x, y + playedLine * 0.5f}, small, withAlpha(white, alpha * playedShare));
    for (auto line = lines.rbegin(); line != lines.rend(); ++line) {
        y -= nameLine;
        words(canvas, *line, Point{x, y + nameLine * 0.5f}, size, withAlpha(white, alpha));
    }
}

void Wall::paintEmpty(Canvas& canvas, float alpha) const {
    const float unit = layout_.unit();
    const float right = static_cast<float>(frame_.width) - frame_.rightInset;
    const Point centre{(layout_.left() + right) * 0.5f, static_cast<float>(frame_.height) * 0.5f};
    if (shelf().showsLibraryLoading()) {
        const float side = spinnerSize * unit;
        drawCoverLoading(canvas, Rect{centre.x - side * 0.5f, centre.y - side * 0.5f, side, side},
                         alpha, seconds());
        return;
    }
    const float size = titleSize * unit;
    const float room =
        std::min(messageWidth * unit, right - layout_.left() - 2.0f * lineEnd * unit);
    const std::vector<std::string> lines = gpu2d::ui::wrapped(text_, focusedHeading(), room, size);
    const float pitch = text_.lineHeight(size);
    float y = centre.y - pitch * static_cast<float>(lines.size() - 1) * 0.5f;
    for (const std::string& each : lines) {
        words(canvas, each, Point{centre.x - text_.measure(each, size) * 0.5f, y}, size,
              withAlpha(white, alpha * controlShare));
        y += pitch;
    }
}

} // namespace opensu::ui
