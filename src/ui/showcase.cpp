#include "showcase.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <variant>

#include "gpu2d/ui/text_fit.hpp"

#include "control_mark.hpp"
#include "home_places.hpp"
#include "interface_theme.hpp"
#include "progress_spinner.hpp"
#include "round_shape.hpp"
#include "theme/contrast.hpp"
#include "tile_content.hpp"
#include "words_at.hpp"

namespace opensu::ui {
namespace {

using Kind = HomeStyle::Press::Kind;

// Lengths in the layout's units, as drawn at 1280 x 800.
constexpr float sectionSize = 16.0f;
constexpr float sectionGap = 28.0f;
constexpr float sectionHeight = 44.0f;
constexpr float sectionMark = 20.0f;
constexpr float stepGlyph = 24.0f;
constexpr float stepGap = 18.0f;
constexpr float stepEdge = 6.0f;
constexpr float pillOut = 12.0f;
constexpr float pillHeight = 34.0f;
constexpr float statusGround = 0.78f;
constexpr float statusGap = 12.0f;
constexpr float statusOut = 16.0f;
constexpr float batterySize = 26.0f;
constexpr float factSize = 15.0f;
constexpr float factGap = 16.0f;
constexpr float titleSize = 17.0f;
constexpr float coverRadius = 10.0f;
constexpr float outline = 3.0f;
constexpr float nameWidth = 560.0f;
constexpr float nameSize = 48.0f;
constexpr float longNameSize = 34.0f;
constexpr float spinnerSize = 60.0f;

// The shades: from the left under the words, up from the rows, and down from the sections.
constexpr float shadeLeft = 0.95f;
constexpr float shadeMiddle = 0.60f;
constexpr float shadeMiddleAt = 0.38f;
constexpr float shadeEndAt = 0.68f;
constexpr float shadeLow = 0.91f;
constexpr float shadeFrom = -88.0f;
constexpr float shadeLowAt = 136.0f;
constexpr float shadeFullAt = 232.0f;
constexpr float shadeTop = 0.55f;
constexpr float shadeTopHeight = 110.0f;

constexpr float ringGap = 4.0f;
constexpr float underDrop = 18.0f;
constexpr float underSize = 15.0f;
constexpr float underDot = 4.5f;

constexpr std::string_view previousKey = "LB";
constexpr std::string_view nextKey = "RB";

constexpr float restWords = 0.65f;
constexpr float restTitle = 0.75f;
/// The most of a line the filter's words take, clear of the row's title.
constexpr float filterShare = 0.6f;

constexpr Colour favouriteInk = unpack(0xffd166);

/// Steam's plain library hero, in pixels.
constexpr float plainHeroHeight = 620.0f;

/// How far down, of a line's height, a drag steps to the next line.
constexpr float dragStep = 100.0f;

/// A shade's cells across and down, enough for the ground's wash to show no edge against it.
constexpr std::size_t shadeCells = 12;
constexpr auto shadeIndices = [] {
    std::array<std::uint32_t, shadeCells * shadeCells * 6> out{};
    std::size_t next = 0;
    for (std::size_t row = 0; row < shadeCells; ++row) {
        for (std::size_t column = 0; column < shadeCells; ++column) {
            const auto corner = static_cast<std::uint32_t>(row * (shadeCells + 1) + column);
            const auto below = static_cast<std::uint32_t>(corner + shadeCells + 1);
            for (const std::uint32_t index :
                 {corner, corner + 1, below + 1, corner, below + 1, below}) {
                out[next++] = index;
            }
        }
    }
    return out;
}();

Rect about(Point centre, float width, float height) noexcept {
    return Rect{centre.x - width * 0.5f, centre.y - height * 0.5f, width, height};
}

Colour readableOn(Colour colour, Colour ground) noexcept {
    return colourOf(theme::readable(tokenOf(colour), tokenOf(ground)));
}

Rect scaledAbout(const Rect& rect, float by) noexcept {
    return about(Point{rect.centreX(), rect.centreY()}, rect.width * by, rect.height * by);
}

} // namespace

Showcase::Showcase(const ShelfTiles& shelf, gpu2d::ui::Typesetter& text, IconAtlas& icons,
                   ConsoleArt& consoleArt, gpu2d::ImageLoader& images, ScriptArt& scriptArt,
                   const input::Prompts& prompts)
    : HomeStyle{shelf}, text_{text}, icons_{icons}, prompts_{prompts}, glyphs_{prompts, text},
      covers_{icons, consoleArt, text}, art_{images}, scriptArt_{scriptArt} {
}

void Showcase::setIconSize(int level) {
    const int kept = clampIconLevel(level);
    if (kept != iconLevel_) {
        iconLevel_ = kept;
        relayout();
    }
}

void Showcase::setFrame(const Frame& frame) {
    frame_ = frame;
    relayout();
    restOn(focus_);
}

void Showcase::setTheme(const theme::InterfaceTheme& tokens) {
    covers_.setTheme(tokens);
    // Without art the theme's own ground is all there is.
    lightArt_ = tokens.home.lightArt || !tokens.showcase.art;
    if (look_ != tokens.showcase) {
        look_ = tokens.showcase;
        relayout();
        restOn(focus_);
    }
    recolour(tokens.palette);
}

void Showcase::setCoverBehind(config::CoverBehind behind) {
    covers_.setCoverBehind(behind);
    ++revision_;
}

void Showcase::recolour(const theme::Palette& palette) {
    const bool wasDark = std::exchange(colours_, nightColours(palette, lightArt_)).dark;
    chosen_ = Pill{colourOf(palette.selected), colourOf(palette.ink)};
    palette_ = palette;
    ring_ = colourOf(palette.focusRing);
    focused_ = Pill{colourOf(palette.focusFill), colourOf(palette.onFocus)};
    if (colours_.dark != wasDark) {
        placeArt();
    }
    ++revision_;
}

void Showcase::setSection(const library::Tab& tab) {
    // The focus goes along when the bumpers change the section it is on.
    const bool along = zone_ == Zone::Sections && tab != tab_ && control_ == chosenSection();
    tab_ = tab;
    if (along) {
        control_ = chosenSection();
    }
    ++revision_;
}

void Showcase::setTabs(const std::vector<DockTab>& tabs) {
    if (tabs != tabs_) {
        tabs_ = tabs;
        ++revision_;
    }
}

void Showcase::setStatus(const Status& status) {
    if (status != status_) {
        status_ = status;
        ++revision_;
    }
}

void Showcase::setTrail(const Trail& trail) {
    if (std::optional<PlaceTitle> title = placeTitle(trail); title && title->filter != filter_) {
        filter_ = std::move(title->filter);
        ++revision_;
    }
}

void Showcase::setTouch(const Touch& touch) {
    if (touch == touch_) {
        return;
    }
    // Back comes and goes before the sections, so the focus keeps its section by what it is.
    const std::vector<ShowcaseControl> was = sections();
    touch_ = touch;
    ++revision_;
    if (zone_ != Zone::Sections || control_ >= was.size()) {
        return;
    }
    const Press& held = was[control_].press;
    const std::vector<ShowcaseControl> now = sections();
    const auto same = std::ranges::find_if(now, [&held](const ShowcaseControl& each) {
        return each.press.kind == held.kind && each.press.tab == held.tab;
    });
    control_ = same == now.end() ? chosenSection() : static_cast<std::size_t>(same - now.begin());
}

void Showcase::relayout() {
    ShowcaseLayout::Input input{.width = static_cast<float>(frame_.width),
                                .height = static_cast<float>(frame_.height),
                                .dp = frame_.dp,
                                .left = frame_.leftInset,
                                .top = frame_.safeTop,
                                .right = frame_.rightInset,
                                .bottom = frame_.safeBottom,
                                .prompts = frame_.bottomInset - frame_.safeBottom,
                                .iconLevel = iconLevel_,
                                .art = look_.art,
                                .square = look_.square,
                                .names = look_.names,
                                .rows = {}};
    const std::vector<library::ShelfRow>& rows = shelf().rows();
    for (const library::ShelfRow& row : rows) {
        input.rows.push_back({.count = row.count, .wraps = row.wraps});
    }
    if (rows.empty() && !tiles().empty()) {
        input.rows.push_back({.count = tiles().size(), .wraps = true});
    }
    layout_ = ShowcaseLayout{input};

    std::vector<LineState> lines;
    lines.reserve(layout_.lines().size());
    std::size_t part = 0;
    for (const ShowcaseLine& each : layout_.lines()) {
        part = each.titled ? 0 : part + 1;
        LineState state{.id = (each.row < rows.size() ? rows[each.row].id : std::string{}) + "#" +
                              std::to_string(part)};
        if (const auto was = std::ranges::find(lines_, state.id, &LineState::id);
            was != lines_.end()) {
            state.column = std::min(was->column, each.count - 1);
            state.scroll.snap(layout_.keepInView(each, state.column, was->scroll.target()));
        }
        lines.push_back(std::move(state));
    }
    lines_ = std::move(lines);
    placeArt();
    ++revision_;
}

void Showcase::placeArt() {
    art_.setPlaces({.art = layout_.art(),
                    .cover = layout_.wholeCover(),
                    .logo = layout_.logo(),
                    .lightGround = !colours_.dark});
}

std::size_t Showcase::columnOf(std::size_t index) const noexcept {
    const std::size_t line = layout_.lineOf(index);
    return line < layout_.lines().size() ? index - layout_.lines()[line].first : 0;
}

void Showcase::restOn(std::size_t index) {
    focus_ = tiles().empty() ? 0 : std::min(index, tiles().size() - 1);
    before_ = focus_;
    focusAt_ = {};
    if (tiles().empty()) {
        zone_ = Zone::Sections;
        control_ = chosenSection();
        at_.snap(0.0f);
        return;
    }
    const std::size_t on = line();
    LineState& state = lines_[on];
    state.column = columnOf(focus_);
    state.scroll.snap(layout_.keepInView(layout_.lines()[on], state.column, state.scroll.target()));
    at_.snap(static_cast<float>(on));
}

void Showcase::shelfSet(std::size_t focus) {
    lines_.clear();
    const bool bare = focus_ == 0 && zone_ == Zone::Sections && layout_.lines().empty();
    relayout();
    art_.refresh();
    if (bare) {
        zone_ = Zone::Rows;
    }
    restOn(focus);
}

void Showcase::shelfUpdated(std::size_t focus, bool first) {
    relayout();
    art_.refresh();
    restOn(focus);
    if (first) {
        zone_ = Zone::Rows;
    }
}

TileWindow Showcase::artWindow() const {
    TileWindow window;
    const SlotRange seen = layout_.linesInView(at_.value());
    const std::size_t last = std::min(seen.last + 1, layout_.lines().size());
    for (std::size_t each = seen.first; each < last; ++each) {
        const SlotRange columns = columnsInView(each);
        const std::size_t first = layout_.lines()[each].first;
        window.push_back(SlotRange{first + columns.first, first + columns.last});
    }
    return window;
}

std::vector<std::size_t> Showcase::wideArtWanted() const {
    std::vector<std::size_t> wanted;
    if (tiles().empty() || !look_.art) {
        return wanted;
    }
    wanted.push_back(focus_);
    if (focus_ + 1 < tiles().size()) {
        wanted.push_back(focus_ + 1);
    }
    if (focus_ > 0) {
        wanted.push_back(focus_ - 1);
    }
    return wanted;
}

artwork::WideArt Showcase::wideArt() const {
    return layout_.art().height > plainHeroHeight ? artwork::WideArt::Large
                                                  : artwork::WideArt::Standard;
}

void Showcase::aimLine(std::size_t line) {
    at_.retarget(static_cast<float>(line));
}

void Showcase::focusOn(std::size_t index, bool still) {
    if (index != focus_) {
        before_ = focus_;
        focus_ = index;
        focusAt_ = now_;
    }
    const std::size_t on = line();
    LineState& state = lines_[on];
    state.column = columnOf(index);
    if (still) {
        return;
    }
    state.scroll.retarget(
        layout_.keepInView(layout_.lines()[on], state.column, state.scroll.target()));
    aimLine(on);
}

bool Showcase::focusTile(std::size_t index) {
    if (index >= tiles().size() || (index == focus_ && zone_ == Zone::Rows)) {
        return false;
    }
    zone_ = Zone::Rows;
    focusOn(index, false);
    return true;
}

bool Showcase::moveLine(int by) {
    const std::vector<ShowcaseLine>& lines = layout_.lines();
    const auto from = static_cast<std::ptrdiff_t>(line());
    const std::ptrdiff_t to = from + by;
    if (to < 0 || to >= static_cast<std::ptrdiff_t>(lines.size())) {
        return false;
    }
    const auto next = static_cast<std::size_t>(to);
    std::size_t column = lines_[next].column;
    if (lines[next].wraps) {
        // Straight up or down, where the whole line is in view.
        const LineState& left = lines_[line()];
        column = static_cast<std::size_t>(
            std::max(std::lround(static_cast<float>(left.column) - left.scroll.target()), 0L));
    }
    focusOn(lines[next].first + std::min(column, lines[next].count - 1), false);
    return true;
}

void Showcase::enter(Zone zone, std::size_t control) {
    zone_ = zone;
    control_ = control;
    if (zone != Zone::Sections && !tiles().empty()) {
        aimLine(line());
    }
}

std::vector<ShowcaseControl> Showcase::sections() const {
    return showcaseSections(tabs_, touch_);
}

std::size_t Showcase::chosenSection() const {
    const std::vector<ShowcaseControl> all = sections();
    const auto chosen = std::ranges::find_if(all, [this](const ShowcaseControl& each) {
        return each.press.kind == Kind::Tab && each.press.tab == tab_;
    });
    return chosen == all.end() ? 0 : static_cast<std::size_t>(chosen - all.begin());
}

bool Showcase::move(gpu2d::ui::Direction direction) {
    using gpu2d::ui::Direction;
    const int across = direction == Direction::Right ? 1 : (direction == Direction::Left ? -1 : 0);
    if (zone_ == Zone::Rows) {
        if (tiles().empty()) {
            enter(Zone::Sections, chosenSection());
            return true;
        }
        if (across != 0) {
            const std::size_t column = columnOf(focus_);
            if (across < 0 ? column == 0 : column + 1 >= layout_.lines()[line()].count) {
                return false;
            }
            focusOn(across < 0 ? focus_ - 1 : focus_ + 1, false);
            return true;
        }
        if (moveLine(direction == Direction::Down ? 1 : -1)) {
            return true;
        }
        if (direction == Direction::Up) {
            enter(Zone::Sections, chosenSection());
            return true;
        }
        return false;
    }
    if (across != 0) {
        const std::size_t count = sections().size();
        if (across < 0 ? control_ == 0 : control_ + 1 >= count) {
            return false;
        }
        control_ = across < 0 ? control_ - 1 : control_ + 1;
        return true;
    }
    if (direction == Direction::Up || tiles().empty()) {
        return false;
    }
    enter(Zone::Rows, 0);
    return true;
}

bool Showcase::focus(std::size_t index) {
    const std::size_t count = tiles().size();
    if (index < count) {
        const bool moved = index != focus_;
        if (!moved && zone_ == Zone::Rows) {
            return false;
        }
        zone_ = Zone::Rows;
        if (moved) {
            // The rows stay under the pointer; a press brings the line to the focus's height.
            focusOn(index, true);
        }
        return true;
    }
    const std::size_t control = index - count;
    if (zone_ == Zone::Sections && control == control_) {
        return false;
    }
    zone_ = Zone::Sections;
    control_ = control;
    return true;
}

bool Showcase::step(int steps) {
    if (tiles().empty()) {
        return false;
    }
    zone_ = Zone::Rows;
    return moveLine(steps > 0 ? 1 : -1);
}

HomeStyle::Press Showcase::pressed() const {
    if (zone_ == Zone::Sections) {
        const std::vector<ShowcaseControl> all = sections();
        return control_ < all.size() ? all[control_].press : Press{Kind::Nothing};
    }
    return {tiles().empty() ? Kind::Nothing : Kind::Tile};
}

void Showcase::pressFocused() {
    if (zone_ == Zone::Rows && !tiles().empty()) {
        pressAt_ = now_;
        focusOn(focus_, false);
    }
}

void Showcase::holdAt(Point at) {
    if (held_ != Held::Nothing) {
        return;
    }
    held_ = Held::Undecided;
    heldDown_ = 0.0f;
    heldLine_ = tiles().empty() ? 0 : line();
    const SlotRange seen = layout_.linesInView(at_.value());
    for (std::size_t each = seen.first; each < seen.last; ++each) {
        const ShowcaseLayout::Place place = layout_.place(each, at_.value());
        if (at.y >= place.titleY && at.y < place.top + place.coverHeight) {
            heldLine_ = each;
        }
    }
}

bool Showcase::drag(Point by) {
    if (tiles().empty()) {
        return false;
    }
    if (held_ == Held::Undecided || held_ == Held::Nothing) {
        held_ = std::abs(by.x) >= std::abs(by.y) ? Held::Across : Held::Down;
    }
    if (held_ == Held::Down) {
        heldDown_ += by.y;
        const float step = dragStep * layout_.unit();
        bool moved = false;
        while (std::abs(heldDown_) >= step) {
            const bool on = heldDown_ < 0.0f;
            heldDown_ += on ? step : -step;
            zone_ = Zone::Rows;
            moved = moveLine(on ? 1 : -1) || moved;
        }
        return moved;
    }
    const ShowcaseLine& line = layout_.lines()[heldLine_];
    if (!line.wraps) {
        motion::VisualIndexEaser& scroll = lines_[heldLine_].scroll;
        const float most = layout_.keepInView(line, line.count - 1, 0.0f);
        const float pitch = layout_.place(heldLine_, at_.value()).pitch;
        scroll.snap(std::clamp(scroll.value() - by.x / pitch, 0.0f, most));
    }
    return false;
}

bool Showcase::release(Point velocity) {
    const Held was = std::exchange(held_, Held::Nothing);
    if (was != Held::Across || heldLine_ >= lines_.size() || layout_.lines()[heldLine_].wraps) {
        return false;
    }
    const ShowcaseLine& line = layout_.lines()[heldLine_];
    motion::VisualIndexEaser& scroll = lines_[heldLine_].scroll;
    const float most = layout_.keepInView(line, line.count - 1, 0.0f);
    const float pitch = layout_.place(heldLine_, at_.value()).pitch;
    scroll.retarget(
        std::clamp(scroll.value() - velocity.x * frame_.flingSeconds / pitch, 0.0f, most));
    return false;
}

std::optional<gpu2d::ui::CellGrid::Spot> Showcase::at(Point at) const {
    using Spot = gpu2d::ui::CellGrid::Spot;
    std::size_t index = tiles().size();
    const float reach = sectionGap * 0.5f * layout_.unit();
    const SectionBar bar = sectionBar();
    for (const Placed& each : bar.sections) {
        const Rect hit{each.rect.x - reach, each.rect.y, each.rect.width + 2.0f * reach,
                       each.rect.height};
        if (hit.contains(at.x, at.y) && at.x >= bar.room.x && at.x < bar.room.right()) {
            return Spot{Spot::Kind::Cell, index};
        }
        ++index;
    }
    const SlotRange seen = layout_.linesInView(at_.value());
    for (std::size_t each = seen.first; each < seen.last; ++each) {
        for (const Cover& cover : coversOf(each)) {
            if (cover.rect.contains(at.x, at.y)) {
                return Spot{Spot::Kind::Cell, cover.index};
            }
        }
    }
    return std::nullopt;
}

float Showcase::sinceMs(Clock::time_point then) const noexcept {
    return std::chrono::duration<float, std::milli>(now_ - then).count();
}

double Showcase::seconds() const noexcept {
    return std::chrono::duration<double>(now_.time_since_epoch()).count();
}

void Showcase::tick(Clock::time_point now) {
    const float dt = std::chrono::duration<float, std::milli>(now - lastTick_).count();
    lastTick_ = now;
    now_ = now;
    at_.step(dt);
    for (LineState& line : lines_) {
        line.scroll.step(dt);
    }
    if (pressAt_ && sinceMs(*pressAt_) >= motion::pulseMs) {
        pressAt_.reset();
    }
    if (!look_.art) {
        return;
    }
    const auto tileAt = [this](std::size_t index) {
        return index < tiles().size() ? &tiles()[index] : nullptr;
    };
    art_.follow(focusedTile(), {tileAt(focus_ + 1), focus_ == 0 ? nullptr : tileAt(focus_ - 1)},
                now);
}

void Showcase::settle() {
    pressAt_.reset();
    focusAt_ = {};
    at_.snap(at_.target());
    for (LineState& line : lines_) {
        line.scroll.snap(line.scroll.target());
    }
    art_.settle();
    ++revision_;
}

bool Showcase::animating() const {
    if (!at_.settled() || pressAt_ || art_.moving(now_) || sinceMs(focusAt_) < motion::growMs ||
        shelf().showsLibraryLoading()) {
        return true;
    }
    if (std::ranges::any_of(lines_, [](const LineState& line) {
            return !line.scroll.settled();
        })) {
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

void Showcase::print(gpu2d::ui::PrintContext& context) const {
    context.out.add(revision_);
    context.out.add(scriptArt_.revision());
    context.out.add(focus_);
    context.out.add(zone_);
    context.out.add(control_);
    context.out.add(prompts_.device.stepsTabs());
    for (const std::string_view key : {previousKey, nextKey}) {
        const std::optional<std::string> cap = glyphs_.capLabel(key);
        context.out.add(std::string_view{cap ? *cap : std::string{}});
    }
    // What a drag scrolled stands still between the finger's moves.
    for (const LineState& line : lines_) {
        context.out.add(line.scroll.value());
    }
    if (animating()) {
        context.out.add(now_);
    }
}

float Showcase::grown(std::size_t index) const noexcept {
    const float t = motion::growScale(sinceMs(focusAt_), 2.0f) - 1.0f;
    if (index == focus_) {
        return t;
    }
    return index == before_ ? 1.0f - t : 0.0f;
}

SlotRange Showcase::columnsInView(std::size_t line) const {
    const ShowcaseLine& shown = layout_.lines()[line];
    if (shown.wraps) {
        return SlotRange{0, shown.count};
    }
    // One more either side, whose art is wanted as the line moves.
    const float scroll = lines_[line].scroll.value();
    const float across = static_cast<float>(frame_.width) / layout_.place(line, at_.value()).pitch;
    const auto first = static_cast<std::size_t>(std::max(std::floor(scroll) - 1.0f, 0.0f));
    const auto last = static_cast<std::size_t>(std::ceil(scroll + across) + 1.0f);
    return SlotRange{std::min(first, shown.count), std::min(last, shown.count)};
}

std::vector<Showcase::Cover> Showcase::coversOf(std::size_t line) const {
    const ShowcaseLine& shown = layout_.lines()[line];
    const ShowcaseLayout::Place place = layout_.place(line, at_.value());
    const float scroll = lines_[line].scroll.value();
    const float wider = place.coverWidth * (layout_.focusGrow() - 1.0f);
    const auto pushedBy = [&](std::size_t larger, std::size_t index) {
        return larger >= shown.first && larger < index ? grown(larger) * wider : 0.0f;
    };
    const SlotRange columns = columnsInView(line);
    std::vector<Cover> out;
    out.reserve(columns.size());
    for (std::size_t column = columns.first; column < columns.last; ++column) {
        const std::size_t index = shown.first + column;
        const float larger = 1.0f + (layout_.focusGrow() - 1.0f) * grown(index);
        // A larger cover takes the room it grows by, so its neighbours stand clear of it.
        const float x = layout_.left() + (static_cast<float>(column) - scroll) * place.pitch +
                        pushedBy(focus_, index) +
                        (before_ == focus_ ? 0.0f : pushedBy(before_, index));
        const float height = place.coverHeight * larger;
        out.push_back(Cover{index, Rect{x, place.top + (place.coverHeight - height) * 0.5f,
                                        place.coverWidth * larger, height}});
    }
    return out;
}

StatusLine Showcase::statusLine() const {
    const float unit = layout_.unit();
    return StatusLine{
        .size = sectionSize * unit, .battery = batterySize * unit, .gap = statusGap * unit};
}

float Showcase::statusLeft() const {
    return static_cast<float>(frame_.width) - layout_.right() + statusOut * layout_.unit() -
           statusLine().width(text_, status_);
}

Showcase::SectionBar Showcase::sectionBar() const {
    const float unit = layout_.unit();
    const float height = sectionHeight * unit;
    const float top = layout_.navY() - height * 0.5f;
    SectionBar bar;
    std::vector<Placed>& out = bar.sections;
    const bool steps = prompts_.device.stepsTabs();
    const float glyph = stepGlyph * unit;
    const float lead = steps ? glyphs_.advance(previousKey, glyph) : 0.0f;
    const float trail = steps ? glyphs_.advance(nextKey, glyph) : 0.0f;
    const float gap = steps ? stepGap * unit : 0.0f;
    // The first button stands in the margin where that is wide enough.
    const float from =
        steps ? std::max(layout_.left(), frame_.leftInset + stepEdge * unit + lead + gap)
              : layout_.left();
    float x = from;
    for (ShowcaseControl& control : sections()) {
        const float width = control.label.empty()
                                ? sectionMark * unit
                                : text_.measure(control.label, sectionSize * unit);
        out.push_back(Placed{std::move(control), Rect{x, top, width, height}});
        x += width + sectionGap * unit;
    }
    // Too many for the room slide, so the one that matters is in it.
    const std::size_t kept = zone_ == Zone::Sections ? control_ : chosenSection();
    const float room = statusLeft() - sectionGap * unit - trail - gap;
    if (kept < out.size() && !out.empty() && out.back().rect.right() > room) {
        const float most = out.back().rect.right() - room;
        const float ahead = kept + 1 < out.size() ? out[kept + 1].rect.right() : most + room;
        const float shift = std::clamp(ahead - room, 0.0f, most);
        for (Placed& each : out) {
            each.rect.x -= shift;
        }
    }
    if (!steps) {
        bar.room = Rect{0.0f, top, statusLeft() - statusGap * unit, height};
        return bar;
    }
    const float end = out.empty() ? from : std::min(out.back().rect.right(), room);
    bar.previous = Rect{from - gap - lead, top, lead, height};
    bar.next = Rect{end + gap, top, trail, height};
    const float reach = pillOut * unit;
    bar.room = Rect{from - reach, top, end - from + 2.0f * reach, height};
    return bar;
}

void Showcase::paint(gpu2d::ui::Painter& painter, const gpu2d::Rect& /*frame*/) {
    Canvas& canvas = painter.canvas;
    const float alpha = painter.alpha;
    gpu2d::ui::paintGround(canvas,
                           gpu2d::Rect{0.0f, 0.0f, static_cast<float>(frame_.width),
                                       static_cast<float>(frame_.height)},
                           colours_.washed, alpha);
    paintScript(canvas, theme::ScriptLayer::Ground, alpha);
    if (look_.art) {
        art_.paintGround(canvas, alpha, now_);
        paintShades(canvas, alpha);
        paintScript(canvas, theme::ScriptLayer::Edge, alpha);
        art_.paintCover(canvas, alpha, coverRadius * layout_.unit(), now_);
    }
    paintRows(canvas, alpha);
    paintFilter(canvas, alpha);
    if (look_.art) {
        paintName(canvas, alpha);
        paintFacts(canvas, alpha);
    } else if (tiles().empty()) {
        paintName(canvas, alpha);
    }
    paintSections(canvas, alpha);
    paintStatus(canvas, alpha);
}

void Showcase::paintScript(Canvas& canvas, theme::ScriptLayer layer, float alpha) {
    scriptArt_.paint(canvas, layer,
                     {.width = static_cast<float>(frame_.width),
                      .height = static_cast<float>(frame_.height),
                      .dp = frame_.dp,
                      .rows = layout_.rowsTop(),
                      .palette = palette_,
                      .alpha = alpha});
}

void Showcase::paintShade(Canvas& canvas, const gpu2d::Rect& band,
                          const std::array<float, 4>& shares) const {
    if (band.width <= 0.0f || band.height <= 0.0f) {
        return;
    }
    std::array<gpu2d::Vertex, (shadeCells + 1) * (shadeCells + 1)> vertices{};
    for (std::size_t row = 0; row <= shadeCells; ++row) {
        for (std::size_t column = 0; column <= shadeCells; ++column) {
            const float x = static_cast<float>(column) / static_cast<float>(shadeCells);
            const float y = static_cast<float>(row) / static_cast<float>(shadeCells);
            const Point at{band.x + band.width * x, band.y + band.height * y};
            const Colour colour =
                withAlpha(colours_.washed.at(at.x / static_cast<float>(std::max(frame_.width, 1)),
                                             at.y / static_cast<float>(std::max(frame_.height, 1))),
                          std::lerp(std::lerp(shares[0], shares[1], x),
                                    std::lerp(shares[2], shares[3], x), y));
            vertices[row * (shadeCells + 1) + column] = gpu2d::Vertex{.x = at.x,
                                                                      .y = at.y,
                                                                      .u = 0.0f,
                                                                      .v = 0.0f,
                                                                      .r = colour.r,
                                                                      .g = colour.g,
                                                                      .b = colour.b,
                                                                      .a = colour.a};
        }
    }
    canvas.mesh(gpu2d::TextureView{}, vertices, shadeIndices);
}

void Showcase::paintShades(Canvas& canvas, float alpha) const {
    const float unit = layout_.unit();
    const Rect art = layout_.art();
    struct Stop {
        float at;
        float share;
    };
    const auto across = [&](const Stop& from, const Stop& to) {
        const float left = std::round(from.at * art.width);
        paintShade(canvas,
                   gpu2d::Rect{left, art.y, std::round(to.at * art.width) - left, art.height},
                   {from.share * alpha, to.share * alpha, from.share * alpha, to.share * alpha});
    };
    across({0.0f, shadeLeft}, {shadeMiddleAt, shadeMiddle});
    across({shadeMiddleAt, shadeMiddle}, {shadeEndAt, 0.0f});
    const auto down = [&](const Stop& from, const Stop& to) {
        const float top = std::round(from.at);
        paintShade(canvas, gpu2d::Rect{0.0f, top, art.width, std::round(to.at) - top},
                   {from.share * alpha, from.share * alpha, to.share * alpha, to.share * alpha});
    };
    const float rows = layout_.rowsTop();
    down({0.0f, shadeTop}, {shadeTopHeight * unit, 0.0f});
    if (scriptArt_.draws(theme::ScriptLayer::Edge)) {
        return;
    }
    down({rows + shadeFrom * unit, 0.0f}, {rows + shadeLowAt * unit, shadeLow});
    down({rows + shadeLowAt * unit, shadeLow},
         {std::max(rows + shadeFullAt * unit, art.bottom()), 1.0f});
}

void Showcase::paintRows(Canvas& canvas, float alpha) {
    const float unit = layout_.unit();
    if (shelf().showsLibraryLoading()) {
        const Rect where = about(Point{static_cast<float>(frame_.width) * 0.5f,
                                       layout_.rowsTop() + layout_.coverWidth()},
                                 spinnerSize * unit, spinnerSize * unit);
        drawCoverLoading(canvas, where, alpha, seconds());
        return;
    }
    const std::vector<library::ShelfRow>& rows = shelf().rows();
    const SlotRange seen = layout_.linesInView(at_.value());
    std::optional<std::pair<Cover, float>> focused;
    for (std::size_t each = seen.first; each < seen.last; ++each) {
        const ShowcaseLine& line = layout_.lines()[each];
        const ShowcaseLayout::Place place = layout_.place(each, at_.value());
        const float shown = place.alpha * alpha;
        if (line.titled && line.row < rows.size()) {
            const float size = titleSize * unit;
            wordsAt(canvas, text_, rows[line.row].title,
                    Point{layout_.left(), place.titleY + size * 0.65f}, size,
                    withAlpha(colours_.words, shown * std::lerp(restTitle, 1.0f, place.near)));
        }
        for (const Cover& cover : coversOf(each)) {
            if (cover.index == focus_) {
                focused.emplace(cover, shown);
            } else {
                paintCover(canvas, cover, shown);
            }
        }
    }
    // Last, so its outline and shadow lie over its neighbours.
    if (focused) {
        paintCover(canvas, focused->first, focused->second);
    }
}

void Showcase::paintFilter(Canvas& canvas, float alpha) const {
    if (filter_.empty()) {
        return;
    }
    const float size = titleSize * layout_.unit();
    const float right = static_cast<float>(frame_.width) - layout_.right();
    const std::string shown =
        gpu2d::ui::fitted(text_, filter_, (right - layout_.left()) * filterShare, size);
    wordsAt(canvas, text_, shown,
            Point{right - text_.measure(shown, size), layout_.rowsTop() + size * 0.65f}, size,
            withAlpha(colours_.softWords, alpha));
}

void Showcase::paintCover(Canvas& canvas, const Cover& cover, float alpha) {
    const Tile& tile = tiles()[cover.index];
    const float radius = coverRadius * layout_.unit();
    Rect rect = cover.rect;
    const bool focused = cover.index == focus_;
    if (focused && pressAt_) {
        rect = scaledAbout(rect, motion::pulseScale(sinceMs(*pressAt_)));
    }
    const RoundRect shape{rect, radius};
    // Where names stand under the covers a shadow would lie on them.
    if (focused && !look_.names) {
        const float unit = layout_.unit();
        RoundRect shadow = shape;
        shadow.rect.y += 14.0f * unit;
        fillSoft(canvas, shadow, 20.0f * unit, [alpha](Point, float) {
            return withAlpha(black, alpha * 0.6f);
        });
    }
    covers_.paint(canvas, tile,
                  {.shape = shape,
                   .alpha = alpha,
                   .ground = colours_.ground,
                   .seconds = seconds(),
                   .dp = frame_.dp});
    if (focused && zone_ == Zone::Rows) {
        paintOutline(canvas, shape, alpha);
    }
    if (look_.names) {
        paintUnder(canvas, cover, alpha);
    }
}

void Showcase::paintUnder(Canvas& canvas, const Cover& cover, float alpha) const {
    const float unit = layout_.unit();
    const float size = underSize * unit;
    const bool focused = cover.index == focus_;
    float x = cover.rect.x;
    const float y = cover.rect.bottom() + underDrop * unit;
    if (focused) {
        const float dot = underDot * unit;
        canvas.fillCircle(Point{x + dot, y}, dot, withAlpha(ring_, alpha));
        x += 3.5f * dot;
    }
    wordsAt(canvas, text_,
            gpu2d::ui::fitted(text_, nameOf(tiles()[cover.index]), cover.rect.right() - x, size),
            Point{x, y}, size, withAlpha(focused ? colours_.words : colours_.softWords, alpha));
}

void Showcase::paintOutline(Canvas& canvas, const RoundRect& shape, float alpha) const {
    const float width = std::max(outline * layout_.unit(), 1.0f);
    const float gap = look_.accentRing ? std::round(ringGap * layout_.unit()) : 0.0f;
    const RoundRect outer = shape.grown(gap + width);
    canvas.strokeRoundRect(onCanvas(outer.rect), outer.radius, width,
                           withAlpha(look_.accentRing ? ring_ : colours_.words, alpha));
}

void Showcase::paintName(Canvas& canvas, float alpha) const {
    const float unit = layout_.unit();
    const Rect box = layout_.logo();
    if (const gpu2d::Texture* logo = art_.logo()) {
        const auto margin = static_cast<float>(art_.logoMargin());
        const auto width = static_cast<float>(logo->width());
        const auto height = static_cast<float>(logo->height());
        const float by = std::min(
            {box.width / (width - margin * 2.0f), box.height / (height - margin * 2.0f), 1.0f});
        canvas.image(logo->view(), wholeOf(*logo),
                     gpu2d::Rect{box.x - margin * by, box.centreY() - height * by * 0.5f,
                                 width * by, height * by},
                     withAlpha(white, alpha));
        return;
    }
    if (art_.logoPending()) {
        return;
    }
    const std::string name = tiles().empty() ? focusedHeading() : focusedTitle();
    const float room = std::min(nameWidth * unit, static_cast<float>(frame_.width) -
                                                      layout_.left() - layout_.right());
    float size = nameSize * unit;
    std::vector<std::string> lines = gpu2d::ui::wrapped(text_, name, room, size);
    std::size_t most = 2;
    if (lines.size() > most) {
        size = longNameSize * unit;
        most = 3;
        lines = gpu2d::ui::wrapped(text_, name, room, size);
    }
    if (lines.size() > most) {
        lines.resize(most);
        lines.back() = gpu2d::ui::fitted(text_, lines.back() + "\xE2\x80\xA6", room, size);
    }
    const float pitch = size * 1.12f;
    float y = box.centreY() - pitch * static_cast<float>(lines.size() - 1) * 0.5f;
    for (const std::string& line : lines) {
        wordsAt(canvas, text_, line, Point{box.x, y}, size, withAlpha(colours_.words, alpha));
        y += pitch;
    }
}

void Showcase::paintFacts(Canvas& canvas, float alpha) const {
    const Tile* tile = focusedTile();
    if (tile == nullptr) {
        return;
    }
    const float unit = layout_.unit();
    const float size = factSize * unit;
    const float y = layout_.metaY();
    const float end = static_cast<float>(frame_.width) - layout_.right();
    float x = layout_.left();
    for (const ShowcaseFact& fact : showcaseFacts(*tile, std::chrono::system_clock::now())) {
        const bool favourite = fact.tone == ShowcaseFact::Tone::Favourite;
        const float mark = favourite ? size + 4.0f * unit : 0.0f;
        const float width = mark + text_.measure(fact.text, size);
        if (x + width > end) {
            return;
        }
        Colour ink = colours_.softWords;
        if (favourite) {
            ink = colours_.dark ? favouriteInk : readableOn(favouriteInk, colours_.ground);
            paintIconMark(canvas, icons_, Icon::QuickStar, Point{x + size * 0.5f, y}, size,
                          withAlpha(ink, alpha));
        } else if (fact.tone == ShowcaseFact::Tone::Notice) {
            ink = colours_.dark ? mix(colours_.accent, white, 0.25f)
                                : readableOn(colours_.accent, colours_.ground);
        }
        wordsAt(canvas, text_, fact.text, Point{x + mark, y}, size, withAlpha(ink, alpha));
        x += width + factGap * unit;
    }
}

void Showcase::paintMark(Canvas& canvas, const ShowcaseControl& control, Point centre, float size,
                         Colour ink) const {
    if (control.lines) {
        paintMenuLines(canvas, centre, size, ink);
    } else if (control.icon) {
        paintIconMark(canvas, icons_, *control.icon, centre, size, ink);
    }
}

void Showcase::paintSections(Canvas& canvas, float alpha) {
    const float unit = layout_.unit();
    const float size = sectionSize * unit;
    const std::size_t chosen = chosenSection();
    const SectionBar bar = sectionBar();
    if (bar.previous.width > 0.0f) {
        const Colour ink = withAlpha(colours_.words, alpha * restWords);
        for (const auto& [key, place] :
             {std::pair{previousKey, bar.previous}, std::pair{nextKey, bar.next}}) {
            glyphs_.paint(canvas, key, Point{place.centreX(), place.centreY()}, stepGlyph * unit,
                          ink);
        }
    }
    const ScopedClip clip{canvas, bar.room};
    std::size_t index = 0;
    for (const Placed& each : bar.sections) {
        const Rect& rect = each.rect;
        const bool focused = zone_ == Zone::Sections && index == control_;
        Colour ink = withAlpha(colours_.words, alpha * restWords);
        if (focused || index == chosen) {
            const Pill& look = focused ? focused_ : chosen_;
            const Rect pill = about(Point{rect.centreX(), rect.centreY()},
                                    rect.width + 2.0f * pillOut * unit, pillHeight * unit);
            canvas.fillRoundRect(onCanvas(pill), pill.height * 0.5f, withAlpha(look.fill, alpha));
            ink = withAlpha(look.words, alpha);
        }
        if (each.control.label.empty()) {
            paintMark(canvas, each.control, Point{rect.centreX(), rect.centreY()},
                      sectionMark * unit, ink);
        } else {
            wordsAt(canvas, text_, each.control.label, Point{rect.x, rect.centreY()}, size, ink);
        }
        ++index;
    }
}

void Showcase::paintStatus(Canvas& canvas, float alpha) const {
    if (!colours_.dark) {
        // The art's top right may be of any colour, which the light shade alone does not cover.
        const float unit = layout_.unit();
        const Rect pill{statusLeft() - pillOut * unit, layout_.navY() - pillHeight * 0.5f * unit,
                        statusLine().width(text_, status_) + 2.0f * pillOut * unit,
                        pillHeight * unit};
        canvas.fillRoundRect(onCanvas(pill), pill.height * 0.5f,
                             withAlpha(colours_.ground, alpha * statusGround));
    }
    statusLine().paint(canvas, text_, status_, Point{statusLeft(), layout_.navY()},
                       withAlpha(colours_.words, alpha));
}

} // namespace opensu::ui
