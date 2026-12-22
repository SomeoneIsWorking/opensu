#include "showcase.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <variant>

#include "gpu2d/ui/text_fit.hpp"

#include "battery_painter.hpp"
#include "hud.hpp"
#include "progress_spinner.hpp"
#include "round_shape.hpp"
#include "tile_content.hpp"
#include "tile_geometry.hpp"

namespace opensu::ui {
namespace {

using Kind = HomeStyle::Press::Kind;

// Lengths in the layout's units, as drawn at 1280 x 800.
constexpr float sectionSize = 16.0f;
constexpr float sectionGap = 28.0f;
constexpr float sectionHeight = 44.0f;
constexpr float sectionMark = 20.0f;
constexpr float underlineDrop = 16.0f;
constexpr float underline = 3.0f;
constexpr float statusGap = 12.0f;
constexpr float statusOut = 16.0f;
constexpr float batterySize = 26.0f;
constexpr float factSize = 15.0f;
constexpr float factGap = 16.0f;
constexpr float buttonSize = 17.0f;
constexpr float buttonGap = 12.0f;
constexpr float buttonPad = 22.0f;
constexpr float buttonMark = 18.0f;
constexpr float buttonMarkGap = 10.0f;
constexpr float titleSize = 17.0f;
constexpr float coverRadius = 10.0f;
constexpr float outline = 3.0f;
constexpr float controlOutlineGap = 3.0f;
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

constexpr float restWords = 0.65f;
constexpr float restTitle = 0.75f;
constexpr float buttonFill = 0.15f;
constexpr float focusFill = 0.20f;
constexpr float absentDim = 0.50f;
constexpr float backdropShare = 0.35f;
constexpr float placeholderFill = 0.08f;

/// The ground white words and logos stand on in a light theme, with a little of its accent.
constexpr Colour nightGround = unpack(0x0b1018);
constexpr float groundAccent = 0.10f;
constexpr Colour factInk = unpack(0xdfe8f5);
constexpr Colour favouriteInk = unpack(0xffd166);

/// Steam's plain library hero, in pixels.
constexpr float plainHeroHeight = 620.0f;

/// How far down, of a line's height, a drag steps to the next line.
constexpr float dragStep = 100.0f;

Rect about(Point centre, float width, float height) noexcept {
    return Rect{centre.x - width * 0.5f, centre.y - height * 0.5f, width, height};
}

Rect scaledAbout(const Rect& rect, float by) noexcept {
    return about(Point{rect.centreX(), rect.centreY()}, rect.width * by, rect.height * by);
}

} // namespace

Showcase::Showcase(const ShelfTiles& shelf, gpu2d::ui::Typesetter& text, IconAtlas& icons,
                   ConsoleArt& consoleArt, gpu2d::ImageLoader& images)
    : HomeStyle{shelf}, text_{text}, icons_{icons}, tilePainter_{icons, consoleArt, text},
      art_{images} {
}

void Showcase::setFrame(const Frame& frame) {
    frame_ = frame;
    relayout();
    restOn(focus_);
}

void Showcase::setTheme(const theme::InterfaceTheme& tokens) {
    tilePainter_.setTheme(tokens);
    recolour(tokens.palette);
}

void Showcase::recolour(const theme::Palette& palette) {
    colours_.accent = colourOf(palette.accent);
    colours_.ground = chromeDark(palette) ? colourOf(palette.ground)
                                          : mix(nightGround, colours_.accent, groundAccent);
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

void Showcase::setTouch(const Touch& touch) {
    if (touch == touch_) {
        return;
    }
    // Back comes and goes before the sections, so the focus keeps its section by what it is.
    const std::vector<ShowcaseControl> was = controls(Zone::Sections);
    touch_ = touch;
    ++revision_;
    if (zone_ != Zone::Sections || control_ >= was.size()) {
        return;
    }
    const Press& held = was[control_].press;
    const std::vector<ShowcaseControl> now = controls(Zone::Sections);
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
    art_.setPlaces({.art = layout_.art(), .cover = layout_.wholeCover(), .logo = layout_.logo()});
    ++revision_;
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
    if (zone_ == Zone::Buttons) {
        zone_ = Zone::Rows;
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
    const Zone zone = zone_;
    relayout();
    art_.refresh();
    restOn(focus);
    // The buttons keep the focus while the shelf changes round them.
    if (zone == Zone::Buttons && control_ < controls(Zone::Buttons).size()) {
        zone_ = zone;
    }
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
    if (tiles().empty()) {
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

std::vector<ShowcaseControl> Showcase::controls(Zone zone) const {
    switch (zone) {
    case Zone::Sections:
        return showcaseSections(tabs_, touch_);
    case Zone::Buttons:
        return showcaseButtons(focusedTile());
    case Zone::Rows:
        break;
    }
    return {};
}

std::size_t Showcase::chosenSection() const {
    const std::vector<ShowcaseControl> all = controls(Zone::Sections);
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
            enter(Zone::Buttons, 0);
            return true;
        }
        return false;
    }
    if (across != 0) {
        const std::size_t count = controls(zone_).size();
        if (across < 0 ? control_ == 0 : control_ + 1 >= count) {
            return false;
        }
        control_ = across < 0 ? control_ - 1 : control_ + 1;
        return true;
    }
    if (zone_ == Zone::Buttons) {
        if (direction == Direction::Up) {
            enter(Zone::Sections, chosenSection());
        } else {
            enter(Zone::Rows, 0);
        }
        return true;
    }
    if (direction == Direction::Up || tiles().empty()) {
        return false;
    }
    enter(Zone::Buttons, 0);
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
            pointedAt_ = now_;
            // The rows stay under the pointer; a press brings the line to the focus's height.
            focusOn(index, true);
        }
        return true;
    }
    const std::size_t sections = controls(Zone::Sections).size();
    const std::size_t control = index - count;
    const Zone zone = control < sections ? Zone::Sections : Zone::Buttons;
    const std::size_t within = control < sections ? control : control - sections;
    if (zone == zone_ && within == control_) {
        return false;
    }
    zone_ = zone;
    control_ = within;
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
    if (zone_ != Zone::Rows) {
        const std::vector<ShowcaseControl> all = controls(zone_);
        return control_ < all.size() ? all[control_].press : Press{Kind::Nothing};
    }
    const std::vector<ShowcaseControl> buttons = controls(Zone::Buttons);
    // A finger's first press on a game shows it, its next one plays it.
    const bool shown = !(touch_.touching && pointedAt_ == now_ && focusedGame() != nullptr);
    return buttons.empty() || !shown ? Press{Kind::Nothing} : buttons.front().press;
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
    for (const Placed& each : placedSections()) {
        const Rect hit{each.rect.x - reach, each.rect.y, each.rect.width + 2.0f * reach,
                       each.rect.height};
        if (hit.contains(at.x, at.y)) {
            return Spot{Spot::Kind::Cell, index};
        }
        ++index;
    }
    for (const Placed& each : placedButtons()) {
        if (each.rect.contains(at.x, at.y)) {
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
    context.out.add(focus_);
    context.out.add(zone_);
    context.out.add(control_);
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
    const float wider = place.coverWidth * (ShowcaseLayout::focusGrow - 1.0f);
    const auto pushedBy = [&](std::size_t larger, std::size_t index) {
        return larger >= shown.first && larger < index ? grown(larger) * wider : 0.0f;
    };
    const SlotRange columns = columnsInView(line);
    std::vector<Cover> out;
    out.reserve(columns.size());
    for (std::size_t column = columns.first; column < columns.last; ++column) {
        const std::size_t index = shown.first + column;
        const float larger = 1.0f + (ShowcaseLayout::focusGrow - 1.0f) * grown(index);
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

float Showcase::statusLeft() const {
    const float unit = layout_.unit();
    const float size = sectionSize * unit;
    float left = static_cast<float>(frame_.width) - layout_.right() + statusOut * unit;
    left -= text_.measure(status_.clock, size);
    if (status_.battery) {
        left -= (2.0f * statusGap + batterySize) * unit +
                text_.measure(std::to_string(status_.battery->percent) + "%", size);
    }
    return left;
}

std::vector<Showcase::Placed> Showcase::placedSections() const {
    const float unit = layout_.unit();
    const float height = sectionHeight * unit;
    std::vector<Placed> out;
    float x = layout_.left();
    for (ShowcaseControl& control : controls(Zone::Sections)) {
        const float width = control.label.empty()
                                ? sectionMark * unit
                                : text_.measure(control.label, sectionSize * unit);
        out.push_back(
            Placed{std::move(control), Rect{x, layout_.navY() - height * 0.5f, width, height}});
        x += width + sectionGap * unit;
    }
    // Too many for the room slide, so the one that matters is in it.
    const std::size_t kept = zone_ == Zone::Sections ? control_ : chosenSection();
    const float room = statusLeft() - sectionGap * unit;
    if (kept < out.size() && !out.empty() && out.back().rect.right() > room) {
        const float most = out.back().rect.right() - room;
        const float ahead = kept + 1 < out.size() ? out[kept + 1].rect.right() : most + room;
        const float shift = std::clamp(ahead - room, 0.0f, most);
        for (Placed& each : out) {
            each.rect.x -= shift;
        }
    }
    return out;
}

std::vector<Showcase::Placed> Showcase::placedButtons() const {
    const float unit = layout_.unit();
    const Rect row = layout_.buttons();
    std::vector<Placed> out;
    float x = row.x;
    for (ShowcaseControl& control : controls(Zone::Buttons)) {
        float width = row.height;
        if (!control.label.empty()) {
            width = text_.measure(control.label, buttonSize * unit) + 2.0f * buttonPad * unit;
            if (control.icon) {
                width += (buttonMark + buttonMarkGap) * unit;
            }
        }
        out.push_back(Placed{std::move(control), Rect{x, row.y, width, row.height}});
        x += width + buttonGap * unit;
    }
    return out;
}

void Showcase::words(Canvas& canvas, std::string_view text, Point start, float size,
                     Colour colour) const {
    text_.draw(canvas, text, Point{start.x, start.y - text_.lineHeight(size) * 0.5f}, size, colour);
}

void Showcase::paint(gpu2d::ui::Painter& painter, const gpu2d::Rect& /*frame*/) {
    Canvas& canvas = painter.canvas;
    const float alpha = painter.alpha;
    canvas.fillRect(gpu2d::Rect{0.0f, 0.0f, static_cast<float>(frame_.width),
                                static_cast<float>(frame_.height)},
                    withAlpha(colours_.ground, alpha));
    art_.paintGround(canvas, alpha, now_);
    paintShades(canvas, alpha);
    art_.paintCover(canvas, alpha, coverRadius * layout_.unit(), now_);
    paintRows(canvas, alpha);
    paintName(canvas, alpha);
    paintFacts(canvas, alpha);
    paintButtons(canvas, alpha);
    paintSections(canvas, alpha);
    paintStatus(canvas, alpha);
}

void Showcase::paintShades(Canvas& canvas, float alpha) const {
    const float unit = layout_.unit();
    const Rect art = layout_.art();
    const auto shade = [&](float share) {
        return withAlpha(colours_.ground, share * alpha);
    };
    struct Stop {
        float at;
        float share;
    };
    const auto across = [&](const Stop& from, const Stop& to) {
        const float left = std::round(from.at * art.width);
        const gpu2d::Rect band{left, art.y, std::round(to.at * art.width) - left, art.height};
        canvas.fillRoundRect(band, 0.0f,
                             gpu2d::Gradient::across(band, shade(from.share), shade(to.share)));
    };
    across({0.0f, shadeLeft}, {shadeMiddleAt, shadeMiddle});
    across({shadeMiddleAt, shadeMiddle}, {shadeEndAt, 0.0f});
    const auto down = [&](const Stop& from, const Stop& to) {
        const gpu2d::Rect band{0.0f, std::round(from.at), art.width,
                               std::round(to.at) - std::round(from.at)};
        if (band.height > 0.0f) {
            canvas.fillRoundRect(band, 0.0f,
                                 gpu2d::Gradient{shade(from.share), shade(to.share),
                                                 Point{0.0f, band.y}, Point{0.0f, band.bottom()}});
        }
    };
    const float rows = layout_.rowsTop();
    down({0.0f, shadeTop}, {shadeTopHeight * unit, 0.0f});
    down({rows + shadeFrom * unit, 0.0f}, {rows + shadeLowAt * unit, shadeLow});
    down({rows + shadeLowAt * unit, shadeLow},
         {std::max(rows + shadeFullAt * unit, art.bottom()), 1.0f});
}

void Showcase::paintRows(Canvas& canvas, float alpha) {
    const float unit = layout_.unit();
    if (shelf().showsLibraryLoading()) {
        const Rect where = about(Point{static_cast<float>(frame_.width) * 0.5f,
                                       layout_.rowsTop() + ShowcaseLayout::coverWidth * unit},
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
            words(canvas, rows[line.row].title, Point{layout_.left(), place.titleY + size * 0.65f},
                  size, withAlpha(white, shown * std::lerp(restTitle, 1.0f, place.near)));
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

void Showcase::paintCover(Canvas& canvas, const Cover& cover, float alpha) {
    const Tile& tile = tiles()[cover.index];
    const float radius = coverRadius * layout_.unit();
    Rect rect = cover.rect;
    const bool focused = cover.index == focus_;
    if (focused && pressAt_) {
        rect = scaledAbout(rect, motion::pulseScale(sinceMs(*pressAt_)));
    }
    const RoundRect shape{rect, radius};
    if (focused) {
        const float unit = layout_.unit();
        RoundRect shadow = shape;
        shadow.rect.y += 14.0f * unit;
        fillSoft(canvas, shadow, 20.0f * unit, [alpha](Point, float) {
            return withAlpha(black, alpha * 0.6f);
        });
    }
    const bool game = std::holds_alternative<library::Game>(tile.item);
    if (game && (tile.art() != nullptr || tile.awaitingArt())) {
        paintGame(canvas, tile, shape, alpha);
    } else {
        TileVisual visual;
        visual.rect = outerForContent(rect);
        visual.cell = std::min(visual.rect.width, visual.rect.height);
        visual.alpha = alpha;
        visual.selectionRing = false;
        visual.dark = true;
        visual.chrome = false;
        showTile(visual, tile);
        if (game) {
            // No badges here, as on the covers beside it.
            visual.runner.reset();
            visual.runnerPicture = nullptr;
            visual.runnerLetters = {};
            visual.update = false;
            visual.playing = false;
            fillRoundRect(canvas, shape, [alpha](Point, float) {
                return withAlpha(white, alpha * placeholderFill);
            });
        }
        visual.seconds = seconds();
        tilePainter_.paint(canvas, visual);
    }
    if (focused && zone_ == Zone::Rows) {
        paintOutline(canvas, shape, alpha);
    }
}

void Showcase::paintGame(Canvas& canvas, const Tile& tile, const RoundRect& shape,
                         float alpha) const {
    const gpu2d::Texture* art = tile.art();
    if (art == nullptr) {
        fillRoundRect(canvas, shape, [alpha](Point, float) {
            return withAlpha(white, alpha * placeholderFill);
        });
        drawCoverLoading(canvas, shape.rect, alpha, seconds());
        return;
    }
    const auto width = static_cast<float>(art->width());
    const auto height = static_cast<float>(art->height());
    gpu2d::TextureView view = art->view();
    view.filter = gpu2d::Filter::Linear;
    const Rect box = artBox(width / height, shape.rect);
    if (box.width < shape.rect.width) {
        // A cover of another shape stands whole on its own colours.
        fillRoundRect(canvas, shape, [this, alpha](Point, float) {
            return withAlpha(colours_.ground, alpha);
        });
        drawTextureRound(canvas, shape, view, coverSource(width, height, shape.rect),
                         withAlpha(white, alpha * backdropShare));
        drawTextureRound(canvas, RoundRect{box, shape.radius * 0.5f}, view, wholeOf(*art),
                         withAlpha(white, alpha));
    } else {
        drawTextureRound(canvas, shape, view, coverSource(width, height, shape.rect),
                         withAlpha(white, alpha));
    }
    if (!std::get<library::Game>(tile.item).installed) {
        fillRoundRect(canvas, shape, [this, alpha](Point, float) {
            return withAlpha(colours_.ground, alpha * absentDim);
        });
    }
}

void Showcase::paintOutline(Canvas& canvas, const RoundRect& shape, float alpha) const {
    const float width = std::max(outline * layout_.unit(), 1.0f);
    const RoundRect outer = shape.grown(width);
    canvas.strokeRoundRect(onCanvas(outer.rect), outer.radius, width, withAlpha(white, alpha));
}

void Showcase::paintName(Canvas& canvas, float alpha) const {
    const float unit = layout_.unit();
    const Rect box = layout_.logo();
    if (const gpu2d::Texture* logo = art_.logo()) {
        const auto width = static_cast<float>(logo->width());
        const auto height = static_cast<float>(logo->height());
        const float by = std::min({box.width / width, box.height / height, 1.0f});
        canvas.image(
            logo->view(), wholeOf(*logo),
            gpu2d::Rect{box.x, box.centreY() - height * by * 0.5f, width * by, height * by},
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
        words(canvas, line, Point{box.x, y}, size, withAlpha(white, alpha));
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
        Colour ink = factInk;
        if (favourite) {
            ink = favouriteInk;
            const auto pixels = static_cast<int>(std::lround(size));
            if (const gpu2d::Texture* star = icons_.mask(Icon::QuickStar, pixels)) {
                canvas.image(star->view(), wholeOf(*star),
                             onCanvas(about(Point{x + size * 0.5f, y}, size, size)),
                             withAlpha(ink, alpha));
            }
        } else if (fact.tone == ShowcaseFact::Tone::Notice) {
            ink = mix(colours_.accent, white, 0.25f);
        }
        words(canvas, fact.text, Point{x + mark, y}, size, withAlpha(ink, alpha));
        x += width + factGap * unit;
    }
}

void Showcase::paintMark(Canvas& canvas, const ShowcaseControl& control, Point centre, float size,
                         Colour ink) const {
    if (control.lines) {
        const float stroke = std::max(size * 0.09f, 1.0f);
        for (const float row : {-0.26f, 0.0f, 0.26f}) {
            const Rect bar = about(Point{centre.x, centre.y + row * size}, size * 0.8f, stroke);
            canvas.fillRoundRect(onCanvas(bar), stroke * 0.5f, ink);
        }
        return;
    }
    if (!control.icon) {
        return;
    }
    if (const gpu2d::Texture* mark =
            icons_.mask(*control.icon, static_cast<int>(std::lround(size)))) {
        canvas.image(mark->view(), wholeOf(*mark), onCanvas(about(centre, size, size)), ink);
    }
}

void Showcase::paintSections(Canvas& canvas, float alpha) {
    const float unit = layout_.unit();
    const float size = sectionSize * unit;
    const std::size_t chosen = chosenSection();
    const ScopedClip clip{canvas, Rect{0.0f, 0.0f, statusLeft() - statusGap * unit,
                                       static_cast<float>(frame_.height)}};
    std::size_t index = 0;
    for (const Placed& each : placedSections()) {
        const Rect& rect = each.rect;
        const bool focused = zone_ == Zone::Sections && index == control_;
        const Colour ink =
            withAlpha(white, alpha * (focused || index == chosen ? 1.0f : restWords));
        if (focused) {
            const Rect pill = about(Point{rect.centreX(), rect.centreY()},
                                    rect.width + 24.0f * unit, 34.0f * unit);
            canvas.fillRoundRect(onCanvas(pill), pill.height * 0.5f,
                                 withAlpha(white, alpha * focusFill));
        } else if (index == chosen) {
            canvas.fillRoundRect(gpu2d::Rect{rect.x,
                                             rect.centreY() + (underlineDrop - underline) * unit,
                                             rect.width, underline * unit},
                                 underline * unit * 0.5f, withAlpha(colours_.accent, alpha));
        }
        if (each.control.label.empty()) {
            paintMark(canvas, each.control, Point{rect.centreX(), rect.centreY()},
                      sectionMark * unit, ink);
        } else {
            words(canvas, each.control.label, Point{rect.x, rect.centreY()}, size, ink);
        }
        ++index;
    }
}

void Showcase::paintButtons(Canvas& canvas, float alpha) {
    const float unit = layout_.unit();
    const float size = buttonSize * unit;
    std::size_t index = 0;
    for (const Placed& each : placedButtons()) {
        const RoundRect body{each.rect, each.rect.height * 0.5f};
        const bool primary = each.control.primary;
        canvas.fillRoundRect(onCanvas(body.rect), body.radius,
                             withAlpha(white, primary ? alpha : alpha * buttonFill));
        if (zone_ == Zone::Buttons && index == control_) {
            paintOutline(canvas, body.grown(controlOutlineGap * unit), alpha);
        }
        const Colour ink = withAlpha(primary ? colours_.ground : white, alpha);
        if (each.control.label.empty()) {
            paintMark(canvas, each.control, Point{body.rect.centreX(), body.rect.centreY()},
                      sectionMark * unit, ink);
        } else {
            float x = body.rect.x + buttonPad * unit;
            if (each.control.icon) {
                paintMark(canvas, each.control,
                          Point{x + buttonMark * 0.5f * unit, body.rect.centreY()},
                          buttonMark * unit, ink);
                x += (buttonMark + buttonMarkGap) * unit;
            }
            words(canvas, each.control.label, Point{x, body.rect.centreY()}, size, ink);
        }
        ++index;
    }
}

void Showcase::paintStatus(Canvas& canvas, float alpha) const {
    const float unit = layout_.unit();
    const float size = sectionSize * unit;
    const Colour ink = withAlpha(white, alpha);
    float x = statusLeft();
    if (status_.battery) {
        const std::string percent = std::to_string(status_.battery->percent) + "%";
        words(canvas, percent, Point{x, layout_.navY()}, size, ink);
        x += text_.measure(percent, size) + statusGap * unit;
        drawBattery(canvas, x, layout_.navY(), batterySize * unit, *status_.battery, ink);
        x += (batterySize + statusGap) * unit;
    }
    words(canvas, status_.clock, Point{x, layout_.navY()}, size, ink);
}

} // namespace opensu::ui
