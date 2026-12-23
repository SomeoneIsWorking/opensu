#include "split.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <variant>

#include "gpu2d/ui/text_fit.hpp"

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
constexpr float headerSize = 20.0f;
constexpr float countSize = 14.0f;
constexpr float headerMark = 22.0f;
constexpr float headerGap = 10.0f;
constexpr float headerAngle = 18.0f;
constexpr float headerReach = 9.0f;
constexpr float headerPill = 34.0f;
constexpr float rowRadius = 9.0f;
constexpr float letterX = 8.0f;
constexpr float letterSize = 12.0f;
constexpr float thumbX = 32.0f;
constexpr float thumbWidth = 22.0f;
constexpr float thumbHeight = 26.0f;
constexpr float thumbRadius = 4.0f;
/// A thumb's picture is decoded to fit in this, which a cover of any usual shape fills it from.
constexpr float thumbDecoded = 40.0f;
constexpr float nameX = 64.0f;
constexpr float nameEnd = 10.0f;
constexpr float nameSize = 15.0f;
constexpr float placeMark = 20.0f;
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
constexpr const char* placesName = "Places";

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
      covers_{icons, consoleArt, text}, ground_{images}, art_{images}, thumbs_{images, icons} {
}

void Split::follow(const observe::Observable<GamePageFacts>& facts) {
    following_ = facts.subscribe([this](const GamePageFacts& next) {
        facts_ = next;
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

void Split::setSection(const library::Tab& tab) {
    if (tab != tab_) {
        tab_ = tab;
        placesChanged();
    }
}

void Split::setTabs(const std::vector<DockTab>& tabs) {
    if (tabs != tabs_) {
        tabs_ = tabs;
        placesChanged();
    }
}

void Split::setPlaces(const Places& places) {
    if (places != places_) {
        places_ = places;
        placesChanged();
        lettersChanged();
    }
}

void Split::placesChanged() {
    const std::string held = place_ < listed_.size() ? listed_[place_].id : std::string{};
    listed_ = homePlaces(tabs_, places_, touch_.touching);
    // All of them stand in the list, so none needs a group to open.
    std::erase_if(listed_, [](const HomePlace& place) {
        return place.group;
    });
    placeShown_ = homePlaceShown(listed_, tab_, places_);
    const auto at = std::ranges::find(listed_, held, &HomePlace::id);
    place_ = at == listed_.end() ? 0 : static_cast<std::size_t>(at - listed_.begin());
    ++revision_;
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
    const bool searching = std::ranges::find(trail, CrumbKind::Search, &Crumb::kind) != trail.end();
    if (*title != title_ || searching != searching_) {
        title_ = std::move(*title);
        searching_ = searching;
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
    placesChanged();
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
        placesScroll_.snap(layout_.keepInView(place_, listed_.size(), placesScroll_.value()));
    }
}

void Split::relayout() {
    layout_ = SplitLayout{{.width = static_cast<float>(frame_.width),
                           .height = static_cast<float>(frame_.height),
                           .dp = frame_.dp,
                           .left = frame_.leftInset,
                           .top = frame_.safeTop,
                           .right = frame_.rightInset,
                           .bottom = frame_.safeBottom,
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
    asks_.set({.gameId = id, .shelf = shelfShown_});
    if (facts_.gameId != id) {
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
    if ((zone_ == Zone::Buttons || zone_ == Zone::Versions) && indexIn(zone_) >= countIn(zone_)) {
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
    case Zone::Places:
        return place_;
    case Zone::Buttons:
        return button_;
    case Zone::Versions:
        return version_;
    }
    return focus_;
}

std::size_t Split::countIn(Zone zone) const {
    switch (zone) {
    case Zone::List:
        return tiles().size();
    case Zone::Header:
        return headerControls().size();
    case Zone::Places:
        return listed_.size();
    case Zone::Buttons:
        return splitButtons(focusedTile(), facts_).size();
    case Zone::Versions:
        return placedVersions().size();
    }
    return 0;
}

void Split::enter(Zone zone, std::size_t index) {
    const bool fromPlaces = zone_ == Zone::Places;
    zone_ = zone;
    if (zone == Zone::List) {
        return;
    }
    indexIn(zone) = index;
    if (zone == Zone::Places) {
        const float from = fromPlaces ? placesScroll_.target() : 0.0f;
        const float to = layout_.keepInView(index, listed_.size(), from);
        if (fromPlaces) {
            placesScroll_.retarget(to);
        } else {
            placesScroll_.snap(to);
        }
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
    case Zone::Places:
        return moveInPlaces(direction);
    case Zone::Header:
        return moveInHeader(direction);
    case Zone::Buttons:
    case Zone::Versions:
        return moveOnPage(direction);
    }
    return false;
}

bool Split::moveInList(Direction direction) {
    const std::size_t count = tiles().size();
    switch (direction) {
    case Direction::Left: {
        const auto shown = std::ranges::find(listed_, placeShown_, &HomePlace::id);
        enter(Zone::Places,
              shown == listed_.end() ? 0 : static_cast<std::size_t>(shown - listed_.begin()));
        return true;
    }
    case Direction::Right:
        if (count == 0) {
            return false;
        }
        enter(Zone::Buttons);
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

bool Split::moveInPlaces(Direction direction) {
    if (direction == Direction::Right) {
        enter(Zone::List);
        return true;
    }
    if (direction == Direction::Left || !along(direction == Direction::Down ? 1 : -1)) {
        return false;
    }
    enter(Zone::Places, place_);
    return true;
}

bool Split::moveInHeader(Direction direction) {
    switch (direction) {
    case Direction::Left:
        return along(-1) || moveInList(Direction::Left);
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
        enter(countIn(Zone::Versions) > 0 ? Zone::Versions : Zone::Buttons);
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

bool Split::leap(int by) {
    pointed_.reset();
    const std::size_t count = countIn(zone_ == Zone::Places ? Zone::Places : Zone::List);
    if (count == 0) {
        return false;
    }
    const std::size_t screenful = std::max<std::size_t>(layout_.rowsInView(), 2) - 1;
    const auto along = [&](std::size_t from) {
        return by < 0 ? from - std::min(from, screenful) : std::min(from + screenful, count - 1);
    };
    if (zone_ == Zone::Places) {
        const std::size_t to = along(place_);
        const bool moved = to != place_;
        enter(Zone::Places, to);
        return moved;
    }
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
    if (zone_ == Zone::Places) {
        add(Zone::Places);
    }
    add(Zone::Buttons);
    add(Zone::Versions);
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
    // The places stay under the pointer.
    indexIn(zone_) = to.index;
    return true;
}

bool Split::step(int steps) {
    pointed_.reset();
    const bool on = steps > 0;
    if (zone_ == Zone::Places) {
        return moveInPlaces(on ? Direction::Down : Direction::Up);
    }
    if (tiles().empty()) {
        return false;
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
            return {Kind::Nothing};
        case HeaderControl::Sort:
            return {Kind::Sort};
        case HeaderControl::Search:
            return {Kind::Search};
        }
        break;
    }
    case Zone::Places:
        // The place shown already only takes the focus back to its names.
        return place_ >= listed_.size() || (listed_[place_].id == placeShown_ &&
                                            atTopOf(listed_[place_], tab_, places_, searching_))
                   ? Press{Kind::Nothing}
                   : listed_[place_].press;
    case Zone::Buttons:
        return button_ < buttons.size() ? buttons[button_].press : Press{Kind::Nothing};
    case Zone::Versions: {
        const std::vector<PlacedVersion> all = placedVersions();
        return version_ < all.size() ? all[version_].press : Press{Kind::Nothing};
    }
    }
    return {Kind::Nothing};
}

void Split::pressFocused() {
    if (const std::optional<std::size_t> name = pressedName()) {
        enter(Zone::List);
        focusOn(*name);
    } else if (zone_ == Zone::Places) {
        enter(Zone::List);
    } else if (zone_ == Zone::Header && headerControls()[header_] == HeaderControl::Place) {
        static_cast<void>(moveInList(Direction::Left));
    }
}

bool Split::back() {
    if (zone_ == Zone::List) {
        return false;
    }
    enter(Zone::List);
    return true;
}

void Split::holdAt(Point at) {
    if (!holdsList_) {
        holdsList_ = layout_.rows().contains(at.x, at.y);
    }
}

bool Split::takesDrag(Point by) const {
    return std::abs(by.y) >= std::abs(by.x);
}

bool Split::drag(Point by) {
    if (holdsList_.value_or(false)) {
        const bool places = zone_ == Zone::Places;
        motion::VisualIndexEaser& scroll = places ? placesScroll_ : scroll_;
        const float most = layout_.mostScroll(places ? listed_.size() : tiles().size());
        scroll.snap(std::clamp(scroll.value() - by.y / layout_.pitch(), 0.0f, most));
    }
    return false;
}

bool Split::release(Point velocity) {
    if (std::exchange(holdsList_, std::nullopt).value_or(false)) {
        const bool places = zone_ == Zone::Places;
        motion::VisualIndexEaser& scroll = places ? placesScroll_ : scroll_;
        const float most = layout_.mostScroll(places ? listed_.size() : tiles().size());
        const float thrown = velocity.y * frame_.flingSeconds / layout_.pitch();
        scroll.retarget(std::clamp(scroll.value() - thrown, 0.0f, most));
    }
    return false;
}

std::optional<gpu2d::ui::CellGrid::Spot> Split::at(Point at) const {
    using Spot = gpu2d::ui::CellGrid::Spot;
    const bool places = zone_ == Zone::Places;
    const std::optional<std::size_t> row =
        layout_.rowAt(places ? listed_.size() : tiles().size(), at.x, at.y,
                      (places ? placesScroll_ : scroll_).value());
    if (row && !places) {
        return Spot{Spot::Kind::Cell, *row};
    }
    std::optional<Control> under;
    if (row) {
        under = Control{Zone::Places, *row};
    }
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
    return static_cast<int>(std::lround(thumbDecoded * layout_.unit()));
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
    placesScroll_.step(dt);
    wantThumbs();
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
    placesScroll_.snap(placesScroll_.target());
    ground_.settle();
    art_.settle();
    ++revision_;
}

bool Split::animating() const {
    const Tile* tile = focusedTile();
    return !scroll_.settled() || !placesScroll_.settled() || ground_.moving(now_) ||
           art_.moving(now_) || shelf().showsLibraryLoading() ||
           (tile != nullptr && tile->awaitingArt());
}

void Split::print(gpu2d::ui::PrintContext& context) const {
    context.out.add(revision_);
    context.out.add(zone_);
    context.out.add(focus_);
    context.out.add(header_);
    context.out.add(place_);
    context.out.add(button_);
    context.out.add(version_);
    context.out.add(pointed_.value_or(tiles().size()));
    context.out.add(scroll_.value());
    context.out.add(placesScroll_.value());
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
    return out;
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
    if (zone_ == Zone::Places) {
        paintPlaces(canvas, alpha);
    } else {
        paintNames(canvas, alpha);
    }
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
        // The name opens the places: Left's angle says so, or three lines to a finger.
        const bool open = zone_ == Zone::Places;
        const float mark = (touch_.touching ? headerSize + headerGap
                            : open          ? 0.0f
                                            : headerAngle) *
                           unit;
        const std::string name =
            gpu2d::ui::fitted(text_, open ? placesName : title_.place, rect.width - mark, size);
        const float nameWidth = text_.measure(name, size);
        const std::string more =
            open ? std::string{}
                 : count_ + (count_.empty() || title_.filter.empty() ? "" : " · ") + title_.filter;
        const float moreX = mark + nameWidth + headerGap * unit;
        const std::string shown = rect.width - moreX > small
                                      ? gpu2d::ui::fitted(text_, more, rect.width - moreX, small)
                                      : std::string{};
        pill(shown.empty() ? mark + nameWidth : moreX + text_.measure(shown, small));
        if (touch_.touching) {
            paintMenuLines(canvas, Point{rect.x + size * 0.5f, rect.centreY()}, size, ink);
        } else if (!open) {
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
    const float size = nameSize * unit;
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
        // The first whole in sight has its letter too, so a long run is never without.
        if (index < letters_.size() && !letters_[index].empty() &&
            (index == top || index == 0 || letters_[index - 1] != letters_[index])) {
            wordsAt(canvas, text_, letters_[index], Point{row.x + letterX * unit, middle},
                    letterSize * unit, withAlpha(focused ? white : rowInk, alpha * faint));
        }
        const Rect thumb{row.x + thumbX * unit, middle - thumbHeight * 0.5f * unit,
                         thumbWidth * unit, thumbHeight * unit};
        paintThumb(canvas, tile, thumb, alpha);
        const auto* game = std::get_if<library::Game>(&tile.item);
        const bool absent =
            game != nullptr && !game->installed && game->source != library::Source::Remote;
        const float x = row.x + nameX * unit;
        const std::string& name = game != nullptr ? game->title : tile.title;
        wordsAt(canvas, text_,
                gpu2d::ui::fitted(text_, name, row.right() - nameEnd * unit - x, size),
                Point{x, middle}, size,
                withAlpha(index == focus_ ? white : rowInk,
                          alpha * (absent && index != focus_ ? absentShare : 1.0f)));
    }
}

void Split::paintThumb(Canvas& canvas, const Tile& tile, const Rect& box, float alpha) const {
    const float unit = layout_.unit();
    if (!std::holds_alternative<library::Game>(tile.item)) {
        paintPlaceMark(canvas, {icons_, consoleArt_}, markOf(tile),
                       Point{box.centreX(), box.centreY()}, placeMark * unit,
                       withAlpha(white, alpha));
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

void Split::paintPlaces(Canvas& canvas, float alpha) const {
    const float unit = layout_.unit();
    const float size = nameSize * unit;
    const float small = letterSize * unit;
    const SlotRange seen = layout_.inView(listed_.size(), placesScroll_.value());
    for (std::size_t index = seen.first; index < seen.last; ++index) {
        const HomePlace& place = listed_[index];
        const Rect row = layout_.row(index, placesScroll_.value());
        paintRow(canvas, row, index == place_, place.id == placeShown_, alpha);
        const Colour ink = withAlpha(index == place_ ? white : rowInk, alpha);
        paintPlaceMark(canvas, {icons_, consoleArt_}, place,
                       Point{row.x + (thumbX + thumbWidth * 0.5f) * unit, row.centreY()},
                       placeMark * unit, ink);
        const float end = row.right() - nameEnd * unit;
        const float count = text_.measure(place.count, small);
        wordsAt(canvas, text_, place.count, Point{end - count, row.centreY()}, small,
                withAlpha(ink, faint));
        const float x = row.x + nameX * unit;
        wordsAt(canvas, text_,
                gpu2d::ui::fitted(text_, place.label, end - count - headerGap * unit - x, size),
                Point{x, row.centreY()}, size, ink);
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
    const RoundRect cover{layout_.cover(), coverRadius * unit};
    RoundRect shadow = cover;
    shadow.rect.y += shadowDrop * unit;
    fillSoft(canvas, shadow, shadowBlur * unit, [alpha](Point, float) {
        return withAlpha(black, alpha * shadowShare);
    });
    // A card for a game with no cover lets what is under it through.
    canvas.fillRoundRect(onCanvas(cover.rect), cover.radius, withAlpha(colours_.ground, alpha));
    covers_.paint(
        canvas, *tile,
        {.shape = cover, .alpha = alpha, .ground = colours_.ground, .seconds = seconds()});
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
                paintMenuLines(canvas, centre, loneMark * unit, withAlpha(white, alpha));
            } else if (control.icon) {
                const bool lit = control.press.kind == Kind::Favourite && facts_.favourite;
                paintIconMark(canvas, icons_, *control.icon, centre, loneMark * unit,
                              withAlpha(lit ? favouriteInk : white, alpha));
            }
            continue;
        }
        float x = body.rect.x + (control.primary ? primaryPad : buttonPad) * unit;
        if (control.icon) {
            paintIconMark(canvas, icons_, *control.icon,
                          Point{x + buttonMark * 0.5f * unit, centre.y}, buttonMark * unit,
                          withAlpha(white, alpha));
            x += (buttonMark + headerGap) * unit;
        }
        wordsAt(canvas, text_, control.label, Point{x, centre.y}, size, withAlpha(white, alpha));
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
