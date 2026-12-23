#include "mapping_board_layout.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace opensu::ui {
namespace {

using gamepad::Button;

// The card at design size, in dp.
constexpr float cardWidthDp = 860.0f;
constexpr float cardHeightDp = 454.0f;
constexpr float frameMarginDp = 16.0f;
constexpr float sideDp = 30.0f;
constexpr float radiusDp = 17.0f;
constexpr float titleTopDp = 18.0f;
constexpr float titleHeightDp = 32.0f;
constexpr float noteTopDp = 50.0f;
constexpr float noteHeightDp = 22.0f;
constexpr Rect boardBox{sideDp, 80.0f, cardWidthDp - 2.0f * sideDp, 272.0f};
constexpr Rect stripBox{sideDp, 366.0f, cardWidthDp - 2.0f * sideDp, 42.0f};
constexpr float hintsTopDp = 418.0f;
constexpr float hintsHeightDp = 28.0f;
// The bindings panel, right of the board and the strip, from the note down.
constexpr float panelGapDp = 24.0f;
constexpr float panelWidthDp = 320.0f;
constexpr float panelLeftDp = boardBox.x + boardBox.width + panelGapDp;
constexpr float wideCardWidthDp = panelLeftDp + panelWidthDp + sideDp;
constexpr Rect panelBox{panelLeftDp, noteTopDp, panelWidthDp,
                        stripBox.y + stripBox.height - noteTopDp};
constexpr float panelPadDp = 10.0f;
constexpr float panelHeaderDp = 34.0f;
constexpr float panelRowDp = 44.0f;
constexpr float panelHeadingDp = 28.0f;
constexpr float panelRowGapDp = 4.0f;

// The board, relative to `boardBox`.
constexpr float chipWidthDp = 38.0f;
constexpr float chipHeightDp = 32.0f;
constexpr float calloutGapDp = 8.0f;
constexpr float calloutHeightDp = 22.0f;
constexpr float sideCalloutDp = 150.0f;
// Between the d-pad and X: "Swap screens" and "Keyboard" whole on the pad, more on a handheld.
constexpr float rightCalloutDp = 84.0f;
constexpr float xCalloutDp = 64.0f;
constexpr float handheldInnerCalloutDp = 130.0f;
constexpr float shoulderCalloutDp = 72.0f;
constexpr float middleCalloutDp = 64.0f;
constexpr float stickCalloutDp = 92.0f;

/// A pad button's place: its chip's centre and where its callout goes.
struct Place {
    Button button;
    float x;
    float y;
    CalloutSide side;
    float calloutWidth;
};

constexpr std::array<Place, 20> gamepadPlaces{{
    {Button::L2, 210.0f, 42.0f, CalloutSide::Above, shoulderCalloutDp},
    {Button::L1, 290.0f, 42.0f, CalloutSide::Above, shoulderCalloutDp},
    {Button::R1, 510.0f, 42.0f, CalloutSide::Above, shoulderCalloutDp},
    {Button::R2, 590.0f, 42.0f, CalloutSide::Above, shoulderCalloutDp},
    {Button::Select, 366.0f, 84.0f, CalloutSide::Above, middleCalloutDp},
    {Button::Start, 434.0f, 84.0f, CalloutSide::Above, middleCalloutDp},
    {Button::Up, 255.0f, 88.0f, CalloutSide::Left, sideCalloutDp},
    {Button::Left, 213.0f, 128.0f, CalloutSide::Left, sideCalloutDp},
    {Button::Right, 297.0f, 128.0f, CalloutSide::Right, rightCalloutDp},
    {Button::Down, 255.0f, 168.0f, CalloutSide::Left, sideCalloutDp},
    {Button::Y, 545.0f, 88.0f, CalloutSide::Right, sideCalloutDp},
    {Button::X, 503.0f, 128.0f, CalloutSide::Left, xCalloutDp},
    {Button::B, 587.0f, 128.0f, CalloutSide::Right, sideCalloutDp},
    {Button::A, 545.0f, 168.0f, CalloutSide::Right, sideCalloutDp},
    {Button::L3, 352.0f, 204.0f, CalloutSide::Below, stickCalloutDp},
    {Button::R3, 448.0f, 204.0f, CalloutSide::Below, stickCalloutDp},
    {Button::L4, 190.0f, 214.0f, CalloutSide::Left, sideCalloutDp},
    {Button::L5, 190.0f, 252.0f, CalloutSide::Left, sideCalloutDp},
    {Button::R4, 610.0f, 214.0f, CalloutSide::Right, sideCalloutDp},
    {Button::R5, 610.0f, 252.0f, CalloutSide::Right, sideCalloutDp},
}};

constexpr std::array<Place, 18> handheldPlaces{{
    {Button::L2, 176.0f, 42.0f, CalloutSide::Above, shoulderCalloutDp},
    {Button::L1, 250.0f, 42.0f, CalloutSide::Above, shoulderCalloutDp},
    {Button::R1, 550.0f, 42.0f, CalloutSide::Above, shoulderCalloutDp},
    {Button::R2, 624.0f, 42.0f, CalloutSide::Above, shoulderCalloutDp},
    {Button::Select, 326.0f, 82.0f, CalloutSide::Above, middleCalloutDp},
    {Button::Start, 474.0f, 82.0f, CalloutSide::Above, middleCalloutDp},
    {Button::L3, 212.0f, 88.0f, CalloutSide::Left, sideCalloutDp},
    {Button::Up, 212.0f, 136.0f, CalloutSide::Left, sideCalloutDp},
    {Button::Left, 170.0f, 174.0f, CalloutSide::Left, sideCalloutDp},
    {Button::Right, 254.0f, 174.0f, CalloutSide::Right, handheldInnerCalloutDp},
    {Button::Down, 212.0f, 212.0f, CalloutSide::Left, sideCalloutDp},
    {Button::Y, 588.0f, 82.0f, CalloutSide::Right, sideCalloutDp},
    {Button::X, 546.0f, 120.0f, CalloutSide::Left, handheldInnerCalloutDp},
    {Button::B, 630.0f, 120.0f, CalloutSide::Right, sideCalloutDp},
    {Button::A, 588.0f, 158.0f, CalloutSide::Right, sideCalloutDp},
    {Button::R3, 588.0f, 206.0f, CalloutSide::Right, sideCalloutDp},
    {Button::L4, 158.0f, 250.0f, CalloutSide::Left, sideCalloutDp},
    {Button::R4, 642.0f, 250.0f, CalloutSide::Right, sideCalloutDp},
}};

/// Where `pad`'s buttons stand on the board.
constexpr std::span<const Place> placesOn(MappingPad pad) noexcept {
    return pad == MappingPad::Handheld ? std::span<const Place>{handheldPlaces}
                                       : std::span<const Place>{gamepadPlaces};
}

// The strip.
constexpr float chipGapDp = 8.0f;
constexpr float chordChipDp = 208.0f;
constexpr float trailingChipDp = 220.0f;
/// A chip whose words are longer than this many letters is wider.
constexpr std::size_t longStripWords = 24;
constexpr float longChipDp = 340.0f;
constexpr float trailingGapDp = 12.0f;

// The picker.
constexpr float popoverPadDp = 10.0f;
constexpr float popoverGapDp = 10.0f;
constexpr float headerDp = 30.0f;
constexpr float gridWidthDp = 530.0f;
constexpr float tileHeightDp = 32.0f;
constexpr float glyphTileDp = 46.0f;
constexpr float extraGlyphDp = 28.0f;
constexpr float textTileDp = 128.0f;
constexpr float tileGapDp = 6.0f;
constexpr float groupGapDp = 16.0f;
constexpr float lineGapDp = 4.0f;
constexpr float popoverMinWidthDp = 180.0f;
/// A word no longer than this many letters ("Esc", "F12") takes a glyph tile.
constexpr std::size_t shortWord = 3;
// A tabbed picker: its tabs down the left, its tiles in a narrower grid of one width on every tab.
constexpr float tabColumnDp = 150.0f;
constexpr float tabHeightDp = 34.0f;
constexpr float tabGapDp = 4.0f;
constexpr float tabsGapDp = 12.0f;
// A tabbed picker fills the card under its title: the grid takes what the tabs and pads leave.
constexpr float tabbedGridDp =
    cardWidthDp - 4.0f * popoverPadDp - tabColumnDp - tabsGapDp - 2.0f * popoverPadDp;

Rect moved(const Rect& box, float dx, float dy) noexcept {
    return Rect{box.x + dx, box.y + dy, box.width, box.height};
}

/// The callout on `side` of `chip`, `width` long.
Rect calloutOf(const Rect& chip, CalloutSide side, float width) noexcept {
    const float y = chip.centreY() - calloutHeightDp * 0.5f;
    switch (side) {
    case CalloutSide::Left:
        return Rect{chip.x - calloutGapDp - width, y, width, calloutHeightDp};
    case CalloutSide::Right:
        return Rect{chip.right() + calloutGapDp, y, width, calloutHeightDp};
    case CalloutSide::Above:
        return Rect{chip.centreX() - width * 0.5f, chip.y - calloutGapDp * 0.5f - calloutHeightDp,
                    width, calloutHeightDp};
    case CalloutSide::Below:
        return Rect{chip.centreX() - width * 0.5f, chip.bottom() + calloutGapDp * 0.5f, width,
                    calloutHeightDp};
    case CalloutSide::Inside:
        break;
    }
    return chip;
}

const Place* placeOf(MappingPad pad, Button button) noexcept {
    const std::span<const Place> places = placesOn(pad);
    const auto found = std::ranges::find(places, button, &Place::button);
    return found == places.end() ? nullptr : &*found;
}

/// Whether `item` is a chip on the strip: not a pad button with a place on the board.
bool onStrip(MappingPad pad, const MappingItem& item) noexcept {
    return placeOf(pad, item.button) == nullptr;
}

/// Whether `item` is one of the strip's scrolling chips, left of the trailing ones.
bool scrolls(MappingPad pad, const MappingItem& item) noexcept {
    return onStrip(pad, item) && !item.trailing;
}

float stripChipWidth(const MappingItem& item) noexcept {
    if (item.trailing) {
        return trailingChipDp;
    }
    if (item.glyphs.empty()) {
        return item.label.size() + item.value.size() > longStripWords ? longChipDp : trailingChipDp;
    }
    return chordChipDp;
}

/// Every item's slot at design size, card at the origin, strip unscrolled.
std::vector<MappingSlot> placeItems(const std::vector<MappingItem>& items, MappingPad pad) {
    std::vector<MappingSlot> slots(items.size());
    float trailingLeft = stripBox.right();
    for (std::size_t i = items.size(); i-- > 0;) {
        if (onStrip(pad, items[i]) && items[i].trailing) {
            const float width = stripChipWidth(items[i]);
            trailingLeft -= width;
            slots[i].chip = Rect{trailingLeft, stripBox.y, width, stripBox.height};
            slots[i].callout = slots[i].chip;
            trailingLeft -= chipGapDp;
        }
    }
    float x = stripBox.x;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const Place* place = placeOf(pad, items[i].button);
        if (place == nullptr) {
            if (!items[i].trailing) {
                const float width = stripChipWidth(items[i]);
                slots[i].chip = Rect{x, stripBox.y, width, stripBox.height};
                slots[i].callout = slots[i].chip;
                x += width + chipGapDp;
            }
            continue;
        }
        const Rect chip{boardBox.x + place->x - chipWidthDp * 0.5f,
                        boardBox.y + place->y - chipHeightDp * 0.5f, chipWidthDp, chipHeightDp};
        slots[i] =
            MappingSlot{chip, calloutOf(chip, place->side, place->calloutWidth), place->side};
    }
    return slots;
}

/// The right edge of the strip's scrolling part, left of the trailing chips.
float chordWindowRight(const std::vector<MappingItem>& items, MappingPad pad,
                       const std::vector<MappingSlot>& slots) noexcept {
    float right = stripBox.right();
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (onStrip(pad, items[i]) && items[i].trailing) {
            right = std::min(right, slots[i].chip.x - trailingGapDp);
        }
    }
    return right;
}

float tileWidth(const MappingChoice& choice) noexcept {
    if (choice.glyphs.empty()) {
        // A percent sign is wider than a letter.
        if (choice.label.size() <= shortWord && !choice.label.ends_with('%')) {
            return glyphTileDp;
        }
        return choice.wide ? 2.0f * textTileDp + tileGapDp : textTileDp;
    }
    return glyphTileDp + static_cast<float>(choice.glyphs.size() - 1) * extraGlyphDp;
}

/// How far to scroll a window `[low, high)` so `[start, end)` is whole in view.
float scrollFor(float start, float end, float low, float high) noexcept {
    return end > high ? end - high : (start < low ? start - low : 0.0f);
}

/// A design-size box scaled by `unit` and moved to the card's corner, `card` being the card in
/// pixels.
class Scaler {
  public:
    Scaler(const Rect& card, float unit) noexcept : card_{card}, unit_{unit} {
    }
    [[nodiscard]] Rect operator()(const Rect& box) const noexcept {
        return Rect{card_.x + box.x * unit_, card_.y + box.y * unit_, box.width * unit_,
                    box.height * unit_};
    }

  private:
    Rect card_;
    float unit_;
};

bool tabbed(const MappingPick& pick) noexcept {
    return pick.tabs.size() > 1;
}

/// How far down `boxes` reach.
float bottomOf(const std::vector<Rect>& boxes) noexcept {
    float bottom = 0.0f;
    for (const Rect& box : boxes) {
        bottom = std::max(bottom, box.bottom());
    }
    return bottom;
}

MappingPopover placePopover(const MappingPick& pick, std::size_t tab, std::size_t choice,
                            const Rect& anchor, const Rect& card) {
    const bool withTabs = tabbed(pick);
    const std::vector<Rect> grid = pickerFocusBoxes(pick, tab);
    // One size on every tab, so stepping the tabs does not move the popover.
    float contentWidth = withTabs ? tabbedGridDp : 0.0f;
    float contentHeight = 0.0f;
    for (std::size_t each = 0; each < std::max<std::size_t>(pick.tabs.size(), 1); ++each) {
        for (const Rect& tile : each == tab ? grid : pickerFocusBoxes(pick, each)) {
            contentWidth = std::max(contentWidth, tile.right());
            contentHeight = std::max(contentHeight, tile.bottom());
        }
    }
    const auto tabCount = static_cast<float>(withTabs ? pick.tabs.size() : 0);
    const float tabsHeight =
        tabCount > 0.0f ? tabCount * (tabHeightDp + tabGapDp) - tabGapDp : 0.0f;
    const float tabsWidth = withTabs ? tabColumnDp + tabsGapDp : 0.0f;
    // Inside the card, under its title and note and clear of the button hints along its foot; a
    // tabbed picker covers the note and the board, naming its button in its own header.
    const float top = withTabs ? noteTopDp : noteTopDp + noteHeightDp;
    const Rect inner{card.x + popoverPadDp, top, card.width - 2.0f * popoverPadDp,
                     hintsTopDp - popoverPadDp - top};
    const float room = inner.height - headerDp - 2.0f * popoverPadDp;
    float bodyHeight = withTabs ? room : std::max(contentHeight, tabsHeight);
    if (std::max(contentHeight, tabsHeight) > room) {
        // Cut the last line shown in half, so it reads as more to come.
        const float line = tileHeightDp + lineGapDp;
        bodyHeight = std::floor((room - tileHeightDp * 0.5f) / line) * line + tileHeightDp * 0.5f;
        bodyHeight = std::max(bodyHeight, std::min(tabsHeight, room));
    }
    const float width =
        withTabs ? inner.width : std::max(contentWidth, popoverMinWidthDp) + 2.0f * popoverPadDp;
    const float height = headerDp + bodyHeight + 2.0f * popoverPadDp;

    const float rightX = anchor.right() + popoverGapDp;
    const float leftX = anchor.x - popoverGapDp - width;
    float x = rightX;
    if (rightX + width > inner.right()) {
        x = leftX >= inner.x
                ? leftX
                : (inner.right() - anchor.right() > anchor.x - inner.x ? rightX : leftX);
    }
    x = std::clamp(x, inner.x, inner.right() - width);
    const float y = std::clamp(anchor.centreY() - height * 0.5f, inner.y, inner.bottom() - height);

    MappingPopover popover;
    popover.modal = withTabs;
    // A modal picker reaches down over the hints, which are its own.
    popover.box =
        Rect{x, y, width, withTabs ? hintsTopDp + hintsHeightDp + popoverPadDp * 0.5f - y : height};
    popover.header =
        Rect{x + popoverPadDp, y + popoverPadDp, width - 2.0f * popoverPadDp, headerDp};
    for (std::size_t each = 0; withTabs && each < pick.tabs.size(); ++each) {
        popover.tabs.push_back(
            Rect{popover.header.x,
                 popover.header.bottom() + static_cast<float>(each) * (tabHeightDp + tabGapDp),
                 tabColumnDp, tabHeightDp});
    }
    popover.body = Rect{popover.header.x + tabsWidth, popover.header.bottom(),
                        popover.header.width - tabsWidth, bodyHeight};
    const float tabHeight = bottomOf(grid);
    const float limit = std::max(tabHeight - bodyHeight, 0.0f);
    float scroll = 0.0f;
    if (choice < grid.size() && grid[choice].height > 0.0f) {
        // The focused line in view, and half the next one when there is one.
        const float next =
            grid[choice].bottom() < tabHeight ? lineGapDp + tileHeightDp * 0.5f : 0.0f;
        scroll = std::clamp(grid[choice].bottom() + next - bodyHeight, 0.0f, limit);
    }
    popover.tiles.reserve(grid.size());
    for (const Rect& tile : grid) {
        popover.tiles.push_back(
            tile.width > 0.0f ? moved(tile, popover.body.x, popover.body.y - scroll) : Rect{});
    }
    const float bar = gpu2d::ui::scrollBarDp;
    popover.track =
        Rect{popover.body.right() + (popoverPadDp - bar) * 0.5f, popover.body.y, bar, bodyHeight};
    popover.scroll = gpu2d::ui::ScrollSpan{bodyHeight, scroll, limit};
    return popover;
}

MappingPanel placePanel(const MappingPanelRows& rows) {
    MappingPanel panel;
    panel.box = panelBox;
    panel.header = Rect{panelBox.x + panelPadDp, panelBox.y + panelPadDp,
                        panelBox.width - 2.0f * panelPadDp, panelHeaderDp};
    panel.body = Rect{panel.header.x, panel.header.bottom(), panel.header.width,
                      panelBox.bottom() - panelPadDp - panel.header.bottom()};
    std::vector<Rect> placed;
    float y = 0.0f;
    for (const bool heading : rows.headings) {
        const float height = heading ? panelHeadingDp : panelRowDp;
        placed.push_back(Rect{panel.body.x, y, panel.body.width, height});
        y += height + panelRowGapDp;
    }
    float scroll = 0.0f;
    if (rows.focus < placed.size()) {
        // The focused row in view, with its level's heading when that fits.
        float top = placed[rows.focus].y;
        if (rows.focus > 0 && rows.headings[rows.focus - 1]) {
            top = placed[rows.focus - 1].y;
        }
        scroll =
            std::max(scrollFor(top, placed[rows.focus].bottom(), 0.0f, panel.body.height), 0.0f);
    }
    for (Rect& row : placed) {
        row.y += panel.body.y - scroll;
    }
    panel.rows = std::move(placed);
    return panel;
}

} // namespace

std::string_view padDrawing(MappingPad pad) noexcept {
    return pad == MappingPad::Handheld ? "pad-board/handheld.svg" : "pad-board/gamepad.svg";
}

std::vector<Rect> mappingFocusBoxes(const std::vector<MappingItem>& items, MappingPad pad) {
    std::vector<Rect> boxes;
    boxes.reserve(items.size());
    for (const MappingSlot& slot : placeItems(items, pad)) {
        boxes.push_back(slot.chip);
    }
    return boxes;
}

std::vector<Rect> pickerFocusBoxes(const MappingPick& pick, std::size_t tab) {
    const std::vector<MappingChoice>& choices = pick.choices;
    const float gridWidth = tabbed(pick) ? tabbedGridDp : gridWidthDp;
    std::vector<Rect> tiles(choices.size());
    std::vector<std::size_t> shown;
    for (std::size_t i = 0; i < choices.size(); ++i) {
        if (!tabbed(pick) || onTab(choices[i], tab)) {
            shown.push_back(i);
        }
    }
    float x = 0.0f;
    float y = 0.0f;
    std::size_t start = 0;
    while (start < shown.size()) {
        std::size_t end = start;
        float groupWidth = -tileGapDp;
        while (end < shown.size() && choices[shown[end]].group == choices[shown[start]].group) {
            groupWidth += tileWidth(choices[shown[end]]) + tileGapDp;
            ++end;
        }
        if (x > 0.0f) {
            x += groupGapDp;
            if (x + groupWidth > gridWidth) {
                x = 0.0f;
                y += tileHeightDp + lineGapDp;
            }
        }
        for (std::size_t i = start; i < end; ++i) {
            const float width = tileWidth(choices[shown[i]]);
            if (x > 0.0f && x + width > gridWidth) {
                x = 0.0f;
                y += tileHeightDp + lineGapDp;
            }
            tiles[shown[i]] = Rect{x, y, width, tileHeightDp};
            x += width + tileGapDp;
        }
        x -= tileGapDp;
        start = end;
    }
    return tiles;
}

MappingLayout layoutMapping(const std::vector<MappingItem>& items, MappingPad pad,
                            std::size_t focus, const MappingPick* pick, std::size_t tab,
                            std::size_t choice, const std::optional<MappingPanelRows>& panel,
                            const Rect& frame, float dp) {
    std::vector<MappingSlot> slots = placeItems(items, pad);
    const Rect window{stripBox.x, stripBox.y, chordWindowRight(items, pad, slots) - stripBox.x,
                      stripBox.height};
    if (focus < items.size() && scrolls(pad, items[focus])) {
        const float scroll =
            scrollFor(slots[focus].chip.x, slots[focus].chip.right(), window.x, window.right());
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (scrolls(pad, items[i])) {
                slots[i].chip = moved(slots[i].chip, -scroll, 0.0f);
                slots[i].callout = slots[i].chip;
            }
        }
    }

    const float cardWidth = panel ? wideCardWidthDp : cardWidthDp;
    const float fit = std::min({1.0f, (frame.width / dp - 2.0f * frameMarginDp) / cardWidth,
                                (frame.height / dp - 2.0f * frameMarginDp) / cardHeightDp});
    MappingLayout layout;
    layout.unit = dp * std::max(fit, 0.1f);
    const float width = cardWidth * layout.unit;
    const float height = cardHeightDp * layout.unit;
    layout.card = Rect{frame.x + (frame.width - width) * 0.5f,
                       frame.y + (frame.height - height) * 0.5f, width, height};
    const Scaler at{layout.card, layout.unit};
    const Rect card{0.0f, 0.0f, cardWidth, cardHeightDp};
    const float across = cardWidth - 2.0f * sideDp;
    layout.radius = radiusDp * layout.unit;
    layout.title = at(Rect{sideDp, titleTopDp, across, titleHeightDp});
    // With the panel, the note runs above the board only.
    layout.note = at(Rect{sideDp, noteTopDp, panel ? boardBox.width : across, noteHeightDp});
    layout.board = at(boardBox);
    layout.drawing = at(Rect{boardBox.x, boardBox.centreY() - boardBox.width * 0.5f, boardBox.width,
                             boardBox.width});
    layout.chordWindow = at(window);
    layout.hints = at(Rect{sideDp, hintsTopDp, across, hintsHeightDp});
    if (panel) {
        MappingPanel placed = placePanel(*panel);
        placed.box = at(placed.box);
        placed.header = at(placed.header);
        placed.body = at(placed.body);
        for (Rect& row : placed.rows) {
            row = at(row);
        }
        layout.panel = std::move(placed);
    }
    if (pick != nullptr && focus < slots.size()) {
        MappingPopover popover =
            placePopover(*pick, tab, choice, slots[focus].chip.united(slots[focus].callout), card);
        popover.box = at(popover.box);
        popover.header = at(popover.header);
        popover.body = at(popover.body);
        popover.track = at(popover.track);
        popover.scroll = gpu2d::ui::ScrollSpan{popover.scroll.shown * layout.unit,
                                               popover.scroll.offset * layout.unit,
                                               popover.scroll.limit * layout.unit};
        for (Rect& box : popover.tabs) {
            box = at(box);
        }
        for (Rect& tile : popover.tiles) {
            if (tile.width > 0.0f) {
                tile = at(tile);
            }
        }
        layout.popover = std::move(popover);
    }
    layout.slots.reserve(slots.size());
    for (const MappingSlot& slot : slots) {
        layout.slots.push_back(MappingSlot{at(slot.chip), at(slot.callout), slot.side});
    }
    return layout;
}

} // namespace opensu::ui
