#include "split.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <variant>

#include "gpu2d/ui/text_fit.hpp"
#include "lucent/text.h"

#include "control_mark.hpp"
#include "empty_shelf.hpp"
#include "round_shape.hpp"
#include "split_words.hpp"
#include "tile_geometry.hpp"
#include "words_at.hpp"

namespace opensu::ui {
namespace {

using Kind = HomeStyle::Press::Kind;
using gpu2d::ui::Direction;

// Lengths in the layout's units, as drawn at 1280 x 800.
constexpr float headerSize = 26.0f;
constexpr float countSize = 18.0f;
constexpr float headerMark = 26.0f;
constexpr float headerGap = 10.0f;
constexpr float headerAngle = 22.0f;
constexpr float headerReach = 9.0f;
constexpr float headerPill = 38.0f;
constexpr float rowRadius = 9.0f;
constexpr float letterX = 8.0f;
constexpr float thumbRadius = 4.0f;
/// A thumb's picture is decoded to fit in this many of its heights, which a cover of any usual
/// shape fills it from.
constexpr float thumbDecoded = 1.5f;
/// A place's mark in the thumb's height.
constexpr float placeMark = 0.77f;
constexpr float statusSize = 15.0f;
constexpr float statusBattery = 26.0f;
constexpr float statusGap = 12.0f;
constexpr float coverRadius = 12.0f;
constexpr float shadowDrop = 16.0f;
constexpr float shadowBlur = 20.0f;
constexpr float titleSize = 34.0f;
constexpr float tallTitleSize = 28.0f;
constexpr float factSize = 15.0f;
constexpr float factGap = 16.0f;
constexpr float buttonRadius = 14.0f;
constexpr float buttonSize = 18.0f;
constexpr float primaryPad = 44.0f;
constexpr float buttonPad = 24.0f;
constexpr float buttonMark = 18.0f;
constexpr float loneMark = 22.0f;
constexpr float statPad = 16.0f;
constexpr float statLabelY = 20.5f;
constexpr float statValueY = 45.5f;
constexpr float statLabel = 12.0f;
constexpr float statValue = 18.0f;
constexpr float chipRadius = 12.0f;
constexpr float chipPad = 18.0f;
constexpr float chipSize = 15.0f;
constexpr float chipGap = 8.0f;
constexpr float labelSize = 13.0f;
/// A folder's page: the line over its covers, the covers and the room round them.
constexpr float insideHeadDrop = 48.0f;
constexpr float insideTop = 46.0f;
constexpr float insideFoot = 22.0f;
constexpr float insideGap = 16.0f;
constexpr float insideRadius = 10.0f;
constexpr float insideMark = 42.0f;
constexpr float insideTitleRise = 13.0f;
constexpr float insideFactDrop = 19.0f;
constexpr float insideLeast = 150.0f;
constexpr float insideMost = 280.0f;
constexpr float insideName = 16.0f;
constexpr float ringGap = 3.0f;
constexpr float ringWidth = 3.0f;
constexpr float wordShadow = 1.0f;

constexpr float artAcross = 0.5f;
constexpr float artFadeFrom = 0.62f;
/// Steam's plain library hero, in pixels.
constexpr float plainHeroHeight = 620.0f;

constexpr Colour panelTint{13, 7, 26, 168};
constexpr Colour rowInk = unpack(0xe9e2f5);
constexpr Colour installedInk = unpack(0x5fe39b);
constexpr Colour favouriteInk = unpack(0xffd166);
constexpr float faint = 0.60f;
constexpr float soft = 0.65f;
constexpr float factShare = 0.75f;
constexpr float absentShare = 0.55f;
constexpr float thumbFill = 0.13f;
constexpr float boxFill = 0.08f;
constexpr float buttonFill = 0.12f;
constexpr float focusFill = 0.20f;
constexpr float pointedFill = 0.10f;
/// The focused name while the focus is on its page.
constexpr float leftShare = 0.40f;
constexpr float shadowShare = 0.65f;
/// The shade the clock and the battery are read on over a bright picture.
constexpr float statusShade = 0.55f;
constexpr float statusShadeDrop = 42.0f;

constexpr std::size_t titleLines = 2;
/// How many names a notch of the wheel passes.
constexpr std::ptrdiff_t wheelRows = 3;

std::filesystem::path thumbOf(const Tile& tile) {
    if (const auto* game = std::get_if<library::Game>(&tile.item)) {
        return game->artwork.empty() ? game->artworkWide : game->artwork;
    }
    return {};
}

/// How a tile that is no game is marked in the list.
HomePlace markOf(const Tile& tile) {
    HomePlace mark;
    if (const auto* console = std::get_if<library::Console>(&tile.item)) {
        mark.console = console->system;
    } else if (std::holds_alternative<library::AddTile>(tile.item)) {
        mark.icon = Icon::QuickPlus;
    } else {
        mark.icon = tile.logo.value_or(Icon::Store);
    }
    return mark;
}

} // namespace

Split::Split(const ShelfTiles& shelf, gpu2d::ui::Typesetter& text, IconAtlas& icons,
             ConsoleArt& consoleArt, gpu2d::ImageLoader& images)
    : HomeStyle{shelf}, text_{text}, icons_{icons}, consoleArt_{consoleArt},
      covers_{icons, consoleArt, text}, ground_{images}, art_{images}, thumbs_{images, icons},
      insides_{images, icons} {
}

void Split::follow(const observe::Observable<GamePageFacts>& facts) {
    following_ = facts.subscribe([this](const GamePageFacts& next) {
        if (facts_.folder != next.folder || facts_.inside.size() != next.inside.size()) {
            insides_.clear();
            inside_ = 0;
            insideScroll_.snap(0.0f);
        }
        facts_ = next;
        wantInside();
        stayOnPage();
        ++revision_;
    });
}

void Split::setFrame(const Frame& frame) {
    const int side = thumbSide();
    frame_ = frame;
    relayout();
    if (thumbSide() != side) {
        thumbs_.clear();
        thumbsWanted_.clear();
    }
    restOn(focus_);
}

void Split::setTheme(const theme::InterfaceTheme& tokens) {
    covers_.setTheme(tokens);
    recolour(tokens.palette);
}

void Split::setCoverBehind(config::CoverBehind behind) {
    covers_.setCoverBehind(behind);
    ++revision_;
}

void Split::recolour(const theme::Palette& palette) {
    colours_ = nightColours(palette);
    ++revision_;
}

void Split::setPlaces(const Places& places) {
    if (places != places_) {
        places_ = places;
        lettersChanged();
    }
}

void Split::lettersChanged() {
    letters_ = places_.byName ? splitLetters(tiles()) : std::vector<std::string>{};
    ++revision_;
}

void Split::setTrail(const Trail& trail) {
    std::optional<PlaceTitle> title = placeTitle(trail);
    if (!title) {
        return;
    }
    if (*title != title_) {
        title_ = std::move(*title);
        ++revision_;
    }
}

void Split::setStatus(const Status& status) {
    if (status != status_) {
        status_ = status;
        ++revision_;
    }
}

void Split::setTouch(const Touch& touch) {
    if (touch == touch_) {
        return;
    }
    const std::vector<HeaderControl> was = headerControls();
    const HeaderControl held = was[std::min(header_, was.size() - 1)];
    const float before = layout_.row(focus_, scroll_.value()).y;
    const float scrolled = scroll_.value();
    const float pitch = layout_.pitch();
    touch_ = touch;
    ++revision_;
    const std::vector<HeaderControl> now = headerControls();
    const auto same = std::ranges::find(now, held);
    header_ = same == now.end() ? 0 : static_cast<std::size_t>(same - now.begin());
    relayout();
    if (layout_.pitch() != pitch) {
        // The rows part for a finger round the one with the focus, or at the top when that is out
        // of sight.
        const Rect& rows = layout_.rows();
        const bool seen = before >= rows.y && before < rows.bottom();
        const float scroll =
            seen ? static_cast<float>(focus_) - (before - rows.y) / layout_.pitch() : scrolled;
        scroll_.snap(std::clamp(scroll, 0.0f, layout_.mostScroll(tiles().size())));
    }
}

void Split::relayout() {
    layout_ = SplitLayout{{.width = static_cast<float>(frame_.width),
                           .height = static_cast<float>(frame_.height),
                           .dp = frame_.dp,
                           .left = frame_.leftInset,
                           .top = frame_.safeTop,
                           .right = frame_.rightInset,
                           .bottom = frame_.bottomInset,
                           .rowText = frame_.rowText,
                           .touching = touch_.touching}};
    ground_.setPlaces({.art = Rect{0.0f, 0.0f, static_cast<float>(frame_.width),
                                   static_cast<float>(frame_.height)},
                       .blurred = true});
    art_.setPlaces({.art = layout_.art(), .across = artAcross, .fadeFrom = artFadeFrom});
    ++revision_;
}

void Split::ask() {
    const library::Game* game = focusedGame();
    const std::string id = game == nullptr ? std::string{} : game->id;
    const std::optional<library::Folder> folder = focusedFolder();
    asks_.set({.gameId = id, .folder = folder, .shelf = shelfShown_});
    if (facts_.gameId != id || facts_.folder != folder) {
        facts_ = {};
    }
    ++revision_;
}

void Split::restOn(std::size_t index) {
    focus_ = tiles().empty() ? 0 : std::min(index, tiles().size() - 1);
    pointed_.reset();
    scroll_.snap(layout_.keepInView(focus_, tiles().size(), scroll_.target()));
    ask();
}

void Split::shelfSet(std::size_t focus) {
    ground_.refresh();
    art_.refresh();
    enter(Zone::List);
    scroll_.snap(0.0f);
    shelfUpdated(focus, true);
}

void Split::shelfUpdated(std::size_t focus, bool /*first*/) {
    const auto games =
        static_cast<std::size_t>(std::ranges::count_if(tiles(), [](const Tile& tile) {
            return std::holds_alternative<library::Game>(tile.item);
        }));
    count_ = games == 0 ? std::string{} : groupedCount(games);
    ground_.refresh();
    art_.refresh();
    thumbsWanted_.clear();
    lettersChanged();
    ++shelfShown_;
    restOn(focus);
    stayOnPage();
}

void Split::stayOnPage() {
    if (zone_ != Zone::List && zone_ != Zone::Header && indexIn(zone_) >= countIn(zone_)) {
        enter(Zone::List);
    }
}

TileWindow Split::artWindow() const {
    if (tiles().empty()) {
        return {};
    }
    return {SlotRange{focus_ == 0 ? 0 : focus_ - 1, std::min(focus_ + 2, tiles().size())}};
}

TileWindow Split::tilesSeen() const {
    const SlotRange seen = layout_.inView(tiles().size(), scroll_.value());
    return seen.size() == 0 ? artWindow() : TileWindow{artWindow().front(), seen};
}

std::vector<std::size_t> Split::wideArtWanted() const {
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

artwork::WideArt Split::wideArt() const {
    return layout_.art().height > plainHeroHeight ? artwork::WideArt::Large
                                                  : artwork::WideArt::Standard;
}

void Split::focusOn(std::size_t index) {
    const bool another = index != focus_;
    focus_ = index;
    scroll_.retarget(layout_.keepInView(focus_, tiles().size(), scroll_.target()));
    if (another) {
        ask();
    }
}

std::size_t& Split::indexIn(Zone zone) noexcept {
    switch (zone) {
    case Zone::List:
        break;
    case Zone::Header:
        return header_;
    case Zone::Buttons:
        return button_;
    case Zone::Versions:
        return version_;
    case Zone::Inside:
        return inside_;
    }
    return focus_;
}

std::size_t Split::countIn(Zone zone) const {
    switch (zone) {
    case Zone::List:
        return tiles().size();
    case Zone::Header:
        return headerControls().size();
    case Zone::Buttons:
        return splitButtons(focusedTile(), facts_).size();
    case Zone::Versions:
        return placedVersions().size();
    case Zone::Inside:
        return facts_.inside.size();
    }
    return 0;
}

void Split::enter(Zone zone, std::size_t index) {
    zone_ = zone;
    if (zone != Zone::List) {
        indexIn(zone) = index;
    }
    if (zone == Zone::Inside) {
        insideScroll_.retarget(insideWall().keepInView(inside_, insideScroll_.target()));
    }
}

bool Split::focusTile(std::size_t index) {
    if (index >= tiles().size() || (index == focus_ && zone_ == Zone::List)) {
        return false;
    }
    pointed_.reset();
    enter(Zone::List);
    focusOn(index);
    return true;
}

bool Split::along(int by) {
    std::size_t& at = indexIn(zone_);
    if (by < 0 ? at == 0 : at + 1 >= countIn(zone_)) {
        return false;
    }
    at = by < 0 ? at - 1 : at + 1;
    return true;
}

bool Split::move(Direction direction) {
    pointed_.reset();
    switch (zone_) {
    case Zone::List:
        return moveInList(direction);
    case Zone::Header:
        return moveInHeader(direction);
    case Zone::Buttons:
    case Zone::Versions:
        return moveOnPage(direction);
    case Zone::Inside:
        return moveInside(direction);
    }
    return false;
}

bool Split::moveInList(Direction direction) {
    const std::size_t count = tiles().size();
    switch (direction) {
    case Direction::Left:
        return false;
    case Direction::Right:
        if (count == 0) {
            return false;
        }
        enter(showsInside() ? Zone::Inside : Zone::Buttons);
        return true;
    case Direction::Up:
        if (focus_ == 0) {
            const std::vector<HeaderControl> all = headerControls();
            enter(Zone::Header, static_cast<std::size_t>(
                                    std::ranges::find(all, HeaderControl::Place) - all.begin()));
        } else {
            focusOn(focus_ - 1);
        }
        return true;
    case Direction::Down:
        if (focus_ + 1 >= count) {
            return false;
        }
        focusOn(focus_ + 1);
        return true;
    }
    return false;
}

bool Split::moveInHeader(Direction direction) {
    switch (direction) {
    case Direction::Left:
        return along(-1);
    case Direction::Right:
        return along(1) || (!layout_.tall() && moveInList(Direction::Right));
    case Direction::Down:
        if (tiles().empty()) {
            return false;
        }
        enter(Zone::List);
        focusOn(focus_);
        return true;
    case Direction::Up:
        if (!layout_.tall() || tiles().empty()) {
            return false;
        }
        enter(showsInside()                 ? Zone::Inside
              : countIn(Zone::Versions) > 0 ? Zone::Versions
                                            : Zone::Buttons);
        return true;
    }
    return false;
}

bool Split::moveOnPage(Direction direction) {
    switch (direction) {
    case Direction::Left:
        if (!along(-1)) {
            enter(Zone::List);
        }
        return true;
    case Direction::Right:
        return along(1);
    case Direction::Up:
        if (zone_ == Zone::Buttons) {
            return false;
        }
        enter(Zone::Buttons);
        return true;
    case Direction::Down:
        if (showsInside()) {
            enter(Zone::Inside, inside_);
            return true;
        }
        if (zone_ == Zone::Buttons && countIn(Zone::Versions) > 0) {
            enter(Zone::Versions);
            return true;
        }
        if (!layout_.tall()) {
            return false;
        }
        enter(Zone::List);
        return true;
    }
    return false;
}

bool Split::moveInside(Direction direction) {
    const std::size_t columns = insideWall().columns();
    const std::size_t count = facts_.inside.size();
    std::size_t to = inside_;
    switch (direction) {
    case Direction::Left:
        if (inside_ % columns == 0) {
            enter(Zone::List);
            return true;
        }
        --to;
        break;
    case Direction::Right:
        if (inside_ % columns + 1 == columns || inside_ + 1 >= count) {
            return false;
        }
        ++to;
        break;
    case Direction::Up:
        if (inside_ < columns) {
            enter(Zone::Buttons);
            return true;
        }
        to -= columns;
        break;
    case Direction::Down:
        if (inside_ / columns == (count - 1) / columns) {
            if (layout_.tall()) {
                enter(Zone::List);
            }
            return layout_.tall();
        }
        to = std::min(to + columns, count - 1);
        break;
    }
    inside_ = to;
    insideScroll_.retarget(insideWall().keepInView(inside_, insideScroll_.target()));
    return true;
}

bool Split::leap(int by) {
    pointed_.reset();
    const std::size_t count = countIn(Zone::List);
    if (count == 0) {
        return false;
    }
    const std::size_t screenful = std::max<std::size_t>(layout_.rowsInView(), 2) - 1;
    const auto along = [&](std::size_t from) {
        return by < 0 ? from - std::min(from, screenful) : std::min(from + screenful, count - 1);
    };
    enter(Zone::List);
    const std::size_t to = letters_.empty() ? along(focus_) : letterJump(letters_, focus_, by);
    if (to == focus_) {
        return false;
    }
    focusOn(to);
    if (!letters_.empty()) {
        // The letter's names follow its first, so that stands near the top.
        const float top = static_cast<float>(to) - 1.0f;
        scroll_.retarget(std::clamp(top, 0.0f, layout_.mostScroll(count)));
    }
    return true;
}

std::vector<Split::Control> Split::controls() const {
    std::vector<Control> out;
    const auto add = [&](Zone zone) {
        const std::size_t count = countIn(zone);
        for (std::size_t i = 0; i < count; ++i) {
            out.push_back({zone, i});
        }
    };
    add(Zone::Header);
    add(Zone::Buttons);
    add(Zone::Versions);
    add(Zone::Inside);
    return out;
}

bool Split::focus(std::size_t index) {
    const std::size_t count = tiles().size();
    if (index < count) {
        const bool moved = pointed_ != index;
        pointed_ = index;
        pointedAt_ = now_;
        return moved && index != focus_;
    }
    pointed_.reset();
    const std::vector<Control> all = controls();
    if (index - count >= all.size()) {
        return false;
    }
    const Control to = all[index - count];
    if (to.zone == zone_ && to.index == indexIn(zone_)) {
        return false;
    }
    zone_ = to.zone;
    indexIn(zone_) = to.index;
    return true;
}

bool Split::step(int steps) {
    pointed_.reset();
    const bool on = steps > 0;
    if (tiles().empty()) {
        return false;
    }
    if (zone_ == Zone::Inside) {
        const float before = insideScroll_.target();
        insideScroll_.retarget(
            std::clamp(before + (on ? 1.0f : -1.0f), 0.0f, insideWall().mostScroll()));
        return insideScroll_.target() != before;
    }
    enter(Zone::List);
    const auto last = static_cast<std::ptrdiff_t>(tiles().size()) - 1;
    const auto to = static_cast<std::size_t>(std::clamp<std::ptrdiff_t>(
        static_cast<std::ptrdiff_t>(focus_) + (on ? wheelRows : -wheelRows), 0, last));
    const bool moved = to != focus_;
    focusOn(to);
    return moved;
}

HomeStyle::Press Split::pressed() const {
    const std::vector<ShowcaseControl> buttons = splitButtons(focusedTile(), facts_);
    if (const std::optional<std::size_t> name = pressedName()) {
        // A press on another name shows it, the next one there plays it.
        return *name == focus_ && !buttons.empty() ? buttons.front().press : Press{Kind::Nothing};
    }
    switch (zone_) {
    case Zone::List:
        return buttons.empty() ? Press{Kind::Nothing} : buttons.front().press;
    case Zone::Header: {
        const std::vector<HeaderControl> all = headerControls();
        switch (header_ < all.size() ? all[header_] : HeaderControl::Place) {
        case HeaderControl::Back:
            return {Kind::Back};
        case HeaderControl::Place:
            return {Kind::Guide};
        case HeaderControl::Sort:
            return {Kind::Sort};
        case HeaderControl::Search:
            return {Kind::Search};
        }
        break;
    }
    case Zone::Buttons:
        return button_ < buttons.size() ? buttons[button_].press : Press{Kind::Nothing};
    case Zone::Versions: {
        const std::vector<PlacedVersion> all = placedVersions();
        return version_ < all.size() ? all[version_].press : Press{Kind::Nothing};
    }
    case Zone::Inside:
        return inside_ < facts_.inside.size() ? Press{.kind = Kind::Inside,
                                                      .folder = facts_.folder,
                                                      .gameId = facts_.inside[inside_].gameId}
                                              : Press{Kind::Nothing};
    }
    return {Kind::Nothing};
}

void Split::pressFocused() {
    if (const std::optional<std::size_t> name = pressedName()) {
        enter(Zone::List);
        focusOn(*name);
    }
}

bool Split::back() {
    if (zone_ == Zone::List) {
        return false;
    }
    enter(Zone::List);
    return true;
}

bool Split::menuAtLeft() const {
    return zone_ == Zone::List || (zone_ == Zone::Header && header_ == 0);
}

void Split::holdAt(Point at) {
    if (!held_) {
        held_ = layout_.rows().contains(at.x, at.y)                   ? Zone::List
                : showsInside() && insidePlace().contains(at.x, at.y) ? Zone::Inside
                                                                      : Zone::Header;
    }
}

bool Split::takesDrag(Point by) const {
    return std::abs(by.y) >= std::abs(by.x);
}

bool Split::drag(Point by) {
    if (held_ == Zone::List) {
        const float most = layout_.mostScroll(tiles().size());
        scroll_.snap(std::clamp(scroll_.value() - by.y / layout_.pitch(), 0.0f, most));
    } else if (held_ == Zone::Inside && showsInside()) {
        const CoverWall wall = insideWall();
        insideScroll_.snap(
            std::clamp(insideScroll_.value() - by.y / wall.pitch(), 0.0f, wall.mostScroll()));
    }
    return false;
}

bool Split::release(Point velocity) {
    const std::optional<Zone> held = std::exchange(held_, std::nullopt);
    const float thrown = velocity.y * frame_.flingSeconds;
    if (held == Zone::List) {
        const float most = layout_.mostScroll(tiles().size());
        scroll_.retarget(std::clamp(scroll_.value() - thrown / layout_.pitch(), 0.0f, most));
    } else if (held == Zone::Inside && showsInside()) {
        const CoverWall wall = insideWall();
        insideScroll_.retarget(
            std::clamp(insideScroll_.value() - thrown / wall.pitch(), 0.0f, wall.mostScroll()));
    }
    return false;
}

std::optional<gpu2d::ui::CellGrid::Spot> Split::at(Point at) const {
    using Spot = gpu2d::ui::CellGrid::Spot;
    if (const std::optional<std::size_t> row =
            layout_.rowAt(tiles().size(), at.x, at.y, scroll_.value())) {
        return Spot{Spot::Kind::Cell, *row};
    }
    std::optional<Control> under;
    const auto look = [&](Zone zone, const auto& placed, float reach) {
        for (std::size_t i = 0; i < placed.size() && !under; ++i) {
            const Rect& rect = placed[i].rect;
            const Rect hit{rect.x - reach, rect.y, rect.width + 2.0f * reach, rect.height};
            if (hit.contains(at.x, at.y)) {
                under = Control{zone, i};
            }
        }
    };
    look(Zone::Header, placedHeader(), headerReach * layout_.unit());
    look(Zone::Buttons, placedButtons(), 0.0f);
    look(Zone::Versions, placedVersions(), 0.0f);
    if (!under && showsInside()) {
        if (const std::optional<std::size_t> cover =
                insideWall().at(at.x, at.y, insideScroll_.value())) {
            under = Control{Zone::Inside, *cover};
        }
    }
    if (!under) {
        return std::nullopt;
    }
    const std::vector<Control> all = controls();
    const auto index = std::ranges::find(all, *under) - all.begin();
    return Spot{Spot::Kind::Cell, tiles().size() + static_cast<std::size_t>(index)};
}

double Split::seconds() const noexcept {
    return std::chrono::duration<double>(now_.time_since_epoch()).count();
}

int Split::thumbSide() const noexcept {
    return static_cast<int>(std::lround(thumbDecoded * layout_.thumb(layout_.rows()).height));
}

void Split::wantThumbs() {
    const SlotRange seen = layout_.inView(tiles().size(), scroll_.value());
    std::vector<std::filesystem::path> wanted;
    wanted.reserve(seen.size());
    for (std::size_t index = seen.first; index < seen.last; ++index) {
        wanted.push_back(thumbOf(tiles()[index]));
    }
    if (wanted != thumbsWanted_) {
        thumbsWanted_ = std::move(wanted);
        for (const std::filesystem::path& file : thumbsWanted_) {
            thumbs_.want(file, thumbSide());
        }
    }
}

void Split::tick(Clock::time_point now) {
    const float dt = std::chrono::duration<float, std::milli>(now - lastTick_).count();
    lastTick_ = now;
    now_ = now;
    scroll_.step(dt);
    insideScroll_.step(dt);
    wantThumbs();
    wantInside();
    const auto tileAt = [this](std::size_t index) {
        return index < tiles().size() ? &tiles()[index] : nullptr;
    };
    const Tile* before = focus_ == 0 ? nullptr : tileAt(focus_ - 1);
    for (SceneArt* art : {&ground_, &art_}) {
        art->follow(focusedTile(), {tileAt(focus_ + 1), before}, now);
    }
}

void Split::settle() {
    scroll_.snap(scroll_.target());
    insideScroll_.snap(insideScroll_.target());
    ground_.settle();
    art_.settle();
    ++revision_;
}

bool Split::animating() const {
    const Tile* tile = focusedTile();
    return !scroll_.settled() || !insideScroll_.settled() || ground_.moving(now_) ||
           art_.moving(now_) || shelf().showsLibraryLoading() ||
           (tile != nullptr && tile->awaitingArt());
}

void Split::print(gpu2d::ui::PrintContext& context) const {
    context.out.add(revision_);
    context.out.add(zone_);
    context.out.add(focus_);
    context.out.add(header_);
    context.out.add(button_);
    context.out.add(version_);
    context.out.add(inside_);
    context.out.add(insideScroll_.value());
    context.out.add(pointed_.value_or(tiles().size()));
    context.out.add(scroll_.value());
    if (animating()) {
        context.out.add(now_);
    }
}

std::vector<Split::HeaderControl> Split::headerControls() const {
    std::vector<HeaderControl> out;
    if (touch_.touching && touch_.back) {
        out.push_back(HeaderControl::Back);
    }
    out.push_back(HeaderControl::Place);
    if (touch_.touching) {
        out.push_back(HeaderControl::Sort);
    }
    out.push_back(HeaderControl::Search);
    return out;
}

std::vector<Split::PlacedHeader> Split::placedHeader() const {
    const float unit = layout_.unit();
    const Rect& line = layout_.header();
    const float mark = headerMark * unit;
    const float gap = 2.0f * headerReach * unit;
    std::vector<PlacedHeader> out;
    float left = line.x;
    float right = line.right();
    const std::vector<HeaderControl> all = headerControls();
    // The marks take their ends of the line, and the place's name what is between.
    for (const HeaderControl control : all) {
        out.push_back({control, Rect{left, line.y, mark, line.height}});
        if (control == HeaderControl::Back) {
            left += mark + gap;
        }
    }
    for (auto placed = out.rbegin(); placed != out.rend(); ++placed) {
        if (placed->control == HeaderControl::Search || placed->control == HeaderControl::Sort) {
            placed->rect.x = right - mark;
            right -= mark + gap;
        } else if (placed->control == HeaderControl::Place) {
            placed->rect.x = left;
            placed->rect.width = std::max(right - left, 0.0f);
        }
    }
    return out;
}

std::vector<Split::PlacedButton> Split::placedButtons() const {
    const float unit = layout_.unit();
    const float height = SplitLayout::buttonHeight * unit;
    std::vector<PlacedButton> out;
    float x = layout_.wordsLeft();
    for (ShowcaseControl& control : splitButtons(focusedTile(), facts_)) {
        float width = height;
        if (!control.label.empty()) {
            const float pad = control.primary ? primaryPad : buttonPad;
            width = text_.measure(control.label, buttonSize * unit) + 2.0f * pad * unit;
            if (control.icon) {
                width += (buttonMark + headerGap) * unit;
            }
        }
        out.push_back({std::move(control), Rect{x, layout_.buttonsTop(), width, height}});
        x += width + SplitLayout::gap * unit;
    }
    if (showsInside() && !out.empty()) {
        // On the line over the covers, at its end.
        const float by = layout_.pageRight() - out.back().rect.right();
        for (PlacedButton& each : out) {
            each.rect.x += by;
            each.rect.y = insideHead() - height * 0.5f;
        }
    }
    return out;
}

float Split::insideHead() const noexcept {
    return layout_.statusY() + insideHeadDrop * layout_.unit();
}

Rect Split::insidePlace() const noexcept {
    const float unit = layout_.unit();
    const float left = layout_.cover().x;
    const float top = insideHead() + insideTop * unit;
    const float foot =
        layout_.tall() ? layout_.panel().y : static_cast<float>(frame_.height) - frame_.bottomInset;
    return Rect{left, top, std::max(layout_.pageRight() - left, 1.0f),
                std::max(foot - insideFoot * unit - top, 1.0f)};
}

CoverWall Split::insideWall() const {
    const float unit = layout_.unit();
    return CoverWall{{.place = insidePlace(),
                      .count = facts_.inside.size(),
                      .gap = insideGap * unit,
                      .leastHeight = insideLeast * unit,
                      .mostWidth = insideMost * unit}};
}

void Split::wantInside() {
    if (!showsInside()) {
        return;
    }
    const CoverWall wall = insideWall();
    const auto side = static_cast<int>(std::lround(wall.coverHeight()));
    const SlotRange seen = wall.inView(insideScroll_.value());
    // A row more, so a scroll finds them there.
    const std::size_t last = std::min(seen.last + wall.columns(), facts_.inside.size());
    for (std::size_t index = seen.first; index < last; ++index) {
        insides_.want(facts_.inside[index].art, side);
    }
}

std::vector<Split::PlacedVersion> Split::placedVersions() const {
    const float unit = layout_.unit();
    const float size = chipSize * unit;
    const float gap = SplitLayout::gap * unit;
    const float end = layout_.pageRight();
    const auto widthOf = [&](const std::string& name, const std::string& note) {
        const float words = text_.measure(name, size) +
                            (note.empty() ? 0.0f : chipGap * unit + text_.measure(note, size));
        return words + 2.0f * chipPad * unit;
    };
    const auto rest = [](std::size_t count) {
        return std::to_string(count) + " more";
    };
    std::vector<PlacedVersion> out;
    const std::vector<PageVersion>& all = facts_.versions;
    float x = layout_.cover().x;
    for (std::size_t i = 0; i < all.size(); ++i) {
        const PageVersion& version = all[i];
        const std::size_t after = all.size() - i - 1;
        const float width = widthOf(version.name, version.note);
        const float needed = after == 0 ? width : width + gap + widthOf(rest(after), {});
        if (i > 0 && x + needed > end) {
            // What does not fit is on the game's own page.
            const std::string more = rest(after + 1);
            out.push_back({.press = {Kind::Details},
                           .name = more,
                           .rect = Rect{x, layout_.versionsTop(), widthOf(more, {}),
                                        SplitLayout::chipHeight * unit}});
            break;
        }
        out.push_back({.press = {.kind = Kind::Version, .gameId = version.gameId},
                       .name = version.name,
                       .note = version.note,
                       .installed = version.installed,
                       .rect = Rect{x, layout_.versionsTop(), std::min(width, end - x),
                                    SplitLayout::chipHeight * unit}});
        x += width + gap;
    }
    return out;
}

StatusLine Split::statusLine() const {
    const float unit = layout_.unit();
    return StatusLine{
        .size = statusSize * unit, .battery = statusBattery * unit, .gap = statusGap * unit};
}

void Split::paint(gpu2d::ui::Painter& painter, const gpu2d::Rect& /*frame*/) {
    Canvas& canvas = painter.canvas;
    const float alpha = painter.alpha;
    canvas.fillRect(gpu2d::Rect{0.0f, 0.0f, static_cast<float>(frame_.width),
                                static_cast<float>(frame_.height)},
                    withAlpha(colours_.ground, alpha));
    ground_.paintGround(canvas, alpha, now_);
    art_.paintGround(canvas, alpha, now_);
    canvas.fillRect(onCanvas(layout_.panel()), withAlpha(panelTint, alpha));
    paintPage(canvas, alpha);
    paintStatus(canvas, alpha);
    paintHeader(canvas, alpha);
    const ScopedClip clip{canvas, layout_.rows()};
    paintNames(canvas, alpha);
}

void Split::paintHeader(Canvas& canvas, float alpha) const {
    const float unit = layout_.unit();
    const float size = headerSize * unit;
    const float small = countSize * unit;
    std::size_t index = 0;
    for (const PlacedHeader& each : placedHeader()) {
        const Rect& rect = each.rect;
        const bool focused = zone_ == Zone::Header && index == header_;
        ++index;
        const Colour ink = withAlpha(white, alpha);
        const auto pill = [&](float width) {
            if (focused) {
                const Rect lit{rect.x - headerReach * unit,
                               rect.centreY() - headerPill * 0.5f * unit,
                               width + 2.0f * headerReach * unit, headerPill * unit};
                canvas.fillRoundRect(onCanvas(lit), lit.height * 0.5f,
                                     withAlpha(white, alpha * focusFill));
            }
        };
        if (each.control != HeaderControl::Place) {
            pill(rect.width);
            Icon icon = Icon::Search;
            if (each.control == HeaderControl::Back) {
                icon = Icon::Back;
            } else if (each.control == HeaderControl::Sort) {
                icon = Icon::QuickSliders;
            }
            paintIconMark(canvas, icons_, icon, Point{rect.centreX(), rect.centreY()}, rect.width,
                          ink);
            continue;
        }
        // The name opens the Guide menu: Left's angle says so, or three lines to a finger.
        const float mark = (touch_.touching ? headerSize + headerGap : headerAngle) * unit;
        const std::string name = gpu2d::ui::fitted(text_, title_.place, rect.width - mark, size);
        const float nameWidth = text_.measure(name, size);
        const std::string more =
            count_ + (count_.empty() || title_.filter.empty() ? "" : " · ") + title_.filter;
        const float moreX = mark + nameWidth + headerGap * unit;
        const std::string shown = rect.width - moreX > small
                                      ? gpu2d::ui::fitted(text_, more, rect.width - moreX, small)
                                      : std::string{};
        pill(shown.empty() ? mark + nameWidth : moreX + text_.measure(shown, small));
        if (touch_.touching) {
            paintMenuLines(canvas, Point{rect.x + size * 0.5f, rect.centreY()}, size, ink);
        } else {
            paintLeftAngle(canvas, Point{rect.x + headerAngle * 0.25f * unit, rect.centreY()}, size,
                           ink);
        }
        wordsAt(canvas, text_, name, Point{rect.x + mark, rect.centreY()}, size, ink);
        wordsAt(canvas, text_, shown, Point{rect.x + moreX, rect.centreY()}, small,
                withAlpha(white, alpha * faint));
    }
}

void Split::paintRow(Canvas& canvas, const Rect& row, bool focused, bool chosen,
                     float alpha) const {
    if (!focused && !chosen) {
        return;
    }
    const float share = focused ? alpha : alpha * leftShare;
    const gpu2d::Rect box = onCanvas(row);
    canvas.fillRoundRect(box, rowRadius * layout_.unit(),
                         gpu2d::Gradient::across(box, withAlpha(colours_.accent, share),
                                                 withAlpha(colours_.accentEnd, share)));
}

void Split::paintNames(Canvas& canvas, float alpha) const {
    const float unit = layout_.unit();
    const float size = layout_.rowText();
    const SlotRange seen = layout_.inView(tiles().size(), scroll_.value());
    const auto top = static_cast<std::size_t>(std::ceil(scroll_.value()));
    for (std::size_t index = seen.first; index < seen.last; ++index) {
        const Tile& tile = tiles()[index];
        const Rect row = layout_.row(index, scroll_.value());
        const bool focused = index == focus_ && zone_ == Zone::List;
        paintRow(canvas, row, focused, index == focus_, alpha);
        if (pointed_ == index && index != focus_) {
            canvas.fillRoundRect(onCanvas(row), rowRadius * unit,
                                 withAlpha(white, alpha * pointedFill));
        }
        const float middle = row.centreY();
        const Colour chosenInk = focused ? colours_.onAccent : white;
        // The first whole in sight has its letter too, so a long run is never without.
        if (index < letters_.size() && !letters_[index].empty() &&
            (index == top || index == 0 || letters_[index - 1] != letters_[index])) {
            wordsAt(canvas, text_, letters_[index], Point{row.x + letterX * unit, middle},
                    layout_.rowSmallText(), withAlpha(focused ? chosenInk : rowInk, alpha * faint));
        }
        paintThumb(canvas, tile, layout_.thumb(row), chosenInk, alpha);
        const auto* game = std::get_if<library::Game>(&tile.item);
        const bool absent =
            game != nullptr && !game->installed && game->source != library::Source::Remote;
        const float x = layout_.nameLeft(row);
        const std::string& name = game != nullptr ? game->title : tile.title;
        wordsAt(canvas, text_, gpu2d::ui::fitted(text_, name, layout_.nameRight(row) - x, size),
                Point{x, middle}, size,
                withAlpha(index == focus_ ? chosenInk : rowInk,
                          alpha * (absent && index != focus_ ? absentShare : 1.0f)));
    }
}

void Split::paintThumb(Canvas& canvas, const Tile& tile, const Rect& box, Colour ink,
                       float alpha) const {
    const float unit = layout_.unit();
    if (!std::holds_alternative<library::Game>(tile.item)) {
        paintPlaceMark(canvas, {icons_, consoleArt_}, markOf(tile),
                       Point{box.centreX(), box.centreY()}, placeMark * box.height,
                       withAlpha(ink, alpha));
        return;
    }
    const RoundRect shape{box, thumbRadius * unit};
    if (const gpu2d::Texture* picture = thumbs_.find(thumbOf(tile), thumbSide())) {
        drawTextureRound(canvas, shape, picture->view(),
                         coverSource(static_cast<float>(picture->width()),
                                     static_cast<float>(picture->height()), box),
                         withAlpha(white, alpha));
    } else {
        canvas.fillRoundRect(onCanvas(box), shape.radius, withAlpha(white, alpha * thumbFill));
    }
}

void Split::paintPage(Canvas& canvas, float alpha) {
    const float unit = layout_.unit();
    const Tile* tile = focusedTile();
    if (tile == nullptr) {
        const float foot = layout_.tall() ? layout_.panel().y : static_cast<float>(frame_.height);
        paintEmptyShelf(canvas, text_,
                        {.place = Rect{layout_.art().x, 0.0f, layout_.art().width, foot},
                         .unit = unit,
                         .loading = shelf().showsLibraryLoading(),
                         .words = focusedHeading(),
                         .seconds = seconds()},
                        alpha);
        return;
    }
    if (showsInside()) {
        paintInsideHead(canvas, *tile, alpha);
        paintButtons(canvas, alpha);
        paintInside(canvas, alpha);
        return;
    }
    const RoundRect cover{layout_.cover(), coverRadius * unit};
    RoundRect shadow = cover;
    shadow.rect.y += shadowDrop * unit;
    fillSoft(canvas, shadow, shadowBlur * unit, [alpha](Point, float) {
        return withAlpha(black, alpha * shadowShare);
    });
    // A card for a game with no cover lets what is under it through.
    canvas.fillRoundRect(onCanvas(cover.rect), cover.radius, withAlpha(colours_.ground, alpha));
    covers_.paint(canvas, *tile,
                  {.shape = cover,
                   .alpha = alpha,
                   .ground = colours_.ground,
                   .seconds = seconds(),
                   .dp = frame_.dp});
    paintTitle(canvas, *tile, alpha);
    paintButtons(canvas, alpha);
    paintStats(canvas, *tile, alpha);
    paintVersions(canvas, alpha);
}

void Split::paintTitle(Canvas& canvas, const Tile& tile, float alpha) const {
    const float unit = layout_.unit();
    const float left = layout_.wordsLeft();
    const float room = layout_.pageRight() - left;
    const float size = (layout_.tall() ? tallTitleSize : titleSize) * unit;
    std::vector<std::string> lines = gpu2d::ui::wrapped(text_, focusedTitle(), room, size);
    if (lines.size() > titleLines) {
        lines.resize(titleLines);
        lines.back() = gpu2d::ui::fitted(text_, lines.back() + "\xE2\x80\xA6", room, size);
    }
    const float drop = wordShadow * unit;
    float y = layout_.titleY();
    // Up from the last, over the art's foot.
    for (auto line = lines.rbegin(); line != lines.rend(); ++line) {
        wordsAt(canvas, text_, *line, Point{left, y + drop}, size,
                withAlpha(black, alpha * shadowShare));
        wordsAt(canvas, text_, *line, Point{left, y}, size, withAlpha(white, alpha));
        y -= text_.lineHeight(size);
    }
    const float small = factSize * unit;
    float x = left;
    for (const ShowcaseFact& fact : splitFacts(tile)) {
        const float width = text_.measure(fact.text, small);
        if (x + width > left + room) {
            return;
        }
        const bool notice = fact.tone == ShowcaseFact::Tone::Notice;
        wordsAt(canvas, text_, fact.text, Point{x, layout_.factsY()}, small,
                notice ? withAlpha(mix(colours_.accent, white, 0.25f), alpha)
                       : withAlpha(white, alpha * factShare));
        x += width + factGap * unit;
    }
}

void Split::paintInsideHead(Canvas& canvas, const Tile& tile, float alpha) const {
    const float unit = layout_.unit();
    const float middle = insideHead();
    const float mark = insideMark * unit;
    float x = layout_.cover().x;
    paintPlaceMark(canvas, {icons_, consoleArt_}, markOf(tile), Point{x + mark * 0.5f, middle},
                   mark, withAlpha(white, alpha));
    x += mark + insideGap * unit;
    const std::vector<PlacedButton> buttons = placedButtons();
    const float end = buttons.empty() ? layout_.pageRight() : buttons.front().rect.x;
    const float room = std::max(end - insideGap * unit - x, 0.0f);
    const float size = titleSize * unit;
    wordsAt(canvas, text_, gpu2d::ui::fitted(text_, focusedTitle(), room, size),
            Point{x, middle - insideTitleRise * unit}, size, withAlpha(white, alpha));
    // The chosen cover's name, which a cover does not always say, else how many there are.
    const float small = factSize * unit;
    const bool chosen = zone_ == Zone::Inside && inside_ < facts_.inside.size();
    const std::string words =
        chosen ? facts_.inside[inside_].title : lucent::text::counted(facts_.inside.size(), "game");
    wordsAt(canvas, text_, gpu2d::ui::fitted(text_, words, room, small),
            Point{x, middle + insideFactDrop * unit}, small,
            withAlpha(white, alpha * (chosen ? 1.0f : factShare)));
}

void Split::paintInside(Canvas& canvas, float alpha) const {
    const float unit = layout_.unit();
    const CoverWall wall = insideWall();
    const auto side = static_cast<int>(std::lround(wall.coverHeight()));
    const Rect place = insidePlace();
    // The ring round a cover at an edge reaches past the place, and a row cut by the foot runs off
    // it.
    const float reach = (ringGap + ringWidth) * unit;
    const ScopedClip clip{canvas, Rect{place.x - reach, place.y - reach, place.width + 2.0f * reach,
                                       place.height + reach + insideFoot * unit}};
    const SlotRange seen = wall.inView(insideScroll_.value());
    for (std::size_t index = seen.first; index < seen.last; ++index) {
        const PageCover& each = facts_.inside[index];
        const Rect box = wall.cover(index, insideScroll_.value());
        const RoundRect shape{box, insideRadius * unit};
        const gpu2d::Texture* picture = insides_.find(each.art, side);
        canvas.fillRoundRect(onCanvas(box), shape.radius, withAlpha(white, alpha * boxFill));
        if (picture != nullptr) {
            const auto width = static_cast<float>(picture->width());
            const auto height = static_cast<float>(picture->height());
            const Rect shown = coverBox(width / height, box);
            drawTextureRound(canvas, RoundRect{shown, shape.radius}, picture->view(),
                             coverSource(width, height, shown), withAlpha(white, alpha));
        } else {
            const float size = insideName * unit;
            const float room = box.width - 2.0f * insideName * unit;
            float y = box.centreY();
            for (const std::string& line : gpu2d::ui::wrapped(text_, each.title, room, size)) {
                wordsAt(canvas, text_, line,
                        Point{box.centreX() - text_.measure(line, size) * 0.5f, y}, size,
                        withAlpha(white, alpha * factShare));
                y += text_.lineHeight(size);
            }
        }
        if (zone_ == Zone::Inside && index == inside_) {
            paintRing(canvas, shape, alpha);
        }
    }
}

void Split::paintRing(Canvas& canvas, const RoundRect& shape, float alpha) const {
    const float width = std::max(ringWidth * layout_.unit(), 1.0f);
    const RoundRect outer = shape.grown(ringGap * layout_.unit() + width);
    canvas.strokeRoundRect(onCanvas(outer.rect), outer.radius, width, withAlpha(white, alpha));
}

void Split::paintButtons(Canvas& canvas, float alpha) const {
    const float unit = layout_.unit();
    const float size = buttonSize * unit;
    std::size_t index = 0;
    for (const PlacedButton& each : placedButtons()) {
        const ShowcaseControl& control = each.control;
        const RoundRect body{each.rect, buttonRadius * unit};
        const gpu2d::Rect box = onCanvas(body.rect);
        const Colour ink = control.primary ? colours_.onAccent : white;
        if (control.primary) {
            canvas.fillRoundRect(box, body.radius,
                                 gpu2d::Gradient::across(box, withAlpha(colours_.accent, alpha),
                                                         withAlpha(colours_.accentEnd, alpha)));
        } else {
            canvas.fillRoundRect(box, body.radius, withAlpha(white, alpha * buttonFill));
        }
        if (zone_ == Zone::Buttons && index == button_) {
            paintRing(canvas, body, alpha);
        }
        ++index;
        const Point centre{body.rect.centreX(), body.rect.centreY()};
        if (control.label.empty()) {
            if (control.lines) {
                paintMenuLines(canvas, centre, loneMark * unit, withAlpha(ink, alpha));
            } else if (control.icon) {
                const bool lit = control.press.kind == Kind::Favourite && facts_.favourite;
                paintIconMark(canvas, icons_, *control.icon, centre, loneMark * unit,
                              withAlpha(lit ? favouriteInk : ink, alpha));
            }
            continue;
        }
        float x = body.rect.x + (control.primary ? primaryPad : buttonPad) * unit;
        if (control.icon) {
            paintIconMark(canvas, icons_, *control.icon,
                          Point{x + buttonMark * 0.5f * unit, centre.y}, buttonMark * unit,
                          withAlpha(ink, alpha));
            x += (buttonMark + headerGap) * unit;
        }
        wordsAt(canvas, text_, control.label, Point{x, centre.y}, size, withAlpha(ink, alpha));
    }
}

void Split::paintStats(Canvas& canvas, const Tile& tile, float alpha) const {
    const float unit = layout_.unit();
    const std::vector<PageStat> stats = splitStats(tile, facts_, std::chrono::system_clock::now());
    const std::vector<Rect> boxes = layout_.stats(stats.size());
    for (std::size_t i = 0; i < stats.size(); ++i) {
        const Rect& box = boxes[i];
        canvas.fillRoundRect(onCanvas(box), buttonRadius * unit, withAlpha(white, alpha * boxFill));
        const float x = box.x + statPad * unit;
        const float room = box.width - 2.0f * statPad * unit;
        wordsAt(canvas, text_, stats[i].label, Point{x, box.y + statLabelY * unit},
                statLabel * unit, withAlpha(white, alpha * soft));
        wordsAt(canvas, text_, gpu2d::ui::fitted(text_, stats[i].value, room, statValue * unit),
                Point{x, box.y + statValueY * unit}, statValue * unit, withAlpha(white, alpha));
    }
}

void Split::paintVersions(Canvas& canvas, float alpha) const {
    const std::vector<PlacedVersion> all = placedVersions();
    if (all.empty()) {
        return;
    }
    const float unit = layout_.unit();
    const float size = chipSize * unit;
    wordsAt(canvas, text_, "Also on", Point{layout_.cover().x, layout_.versionsLabelY()},
            labelSize * unit, withAlpha(white, alpha * soft));
    std::size_t index = 0;
    for (const PlacedVersion& each : all) {
        const RoundRect body{each.rect, chipRadius * unit};
        canvas.fillRoundRect(onCanvas(body.rect), body.radius, withAlpha(white, alpha * boxFill));
        if (zone_ == Zone::Versions && index == version_) {
            paintRing(canvas, body, alpha);
        }
        ++index;
        const float x = body.rect.x + chipPad * unit;
        // A pixel more, so a chip as wide as its words never cuts them by a rounding.
        const float end = body.rect.right() - chipPad * unit + 1.0f;
        const std::string name = gpu2d::ui::fitted(text_, each.name, end - x, size);
        wordsAt(canvas, text_, name, Point{x, body.rect.centreY()}, size, withAlpha(white, alpha));
        const float noteX = x + text_.measure(name, size) + chipGap * unit;
        if (!each.note.empty() && noteX < end) {
            wordsAt(canvas, text_, gpu2d::ui::fitted(text_, each.note, end - noteX, size),
                    Point{noteX, body.rect.centreY()}, size,
                    each.installed ? withAlpha(installedInk, alpha)
                                   : withAlpha(white, alpha * faint));
        }
    }
}

void Split::paintStatus(Canvas& canvas, float alpha) const {
    if (const Tile* tile = focusedTile(); tile != nullptr && !thumbOf(*tile).empty()) {
        const Rect& art = layout_.art();
        const gpu2d::Rect shade = onCanvas(
            Rect{art.x, 0.0f, art.width, layout_.statusY() + statusShadeDrop * layout_.unit()});
        canvas.fillRoundRect(shade, 0.0f,
                             gpu2d::Gradient{withAlpha(black, alpha * statusShade),
                                             withAlpha(black, 0.0f), gpu2d::Point{shade.x, shade.y},
                                             gpu2d::Point{shade.x, shade.bottom()}});
    }
    const StatusLine line = statusLine();
    const float x = layout_.statusRight() - line.width(text_, status_);
    const float drop = wordShadow * layout_.unit();
    line.paint(canvas, text_, status_, Point{x, layout_.statusY() + drop},
               withAlpha(black, alpha * shadowShare));
    line.paint(canvas, text_, status_, Point{x, layout_.statusY()}, withAlpha(white, alpha));
}

} // namespace opensu::ui
