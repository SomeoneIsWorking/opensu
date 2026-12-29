// mapping_board_layout — where the mapping page's parts go: the card, the controller board with a
// chip per pad button in its place and its callout toward the nearest edge, the strip of settings
// under it, the bindings panel right of both, or under them at the screen's own size where the
// screen is taller than wide (a heading per level, rows under it with their buttons at the right,
// scrolled to the focused row), and the picker popover beside the focused
// chip: its tabs down its left side when it has more than one, and the chosen tab's tiles in lines
// by group, scrolled to the focused tile, with a scroll bar and the next line cut in half when
// there are more below. Everything is laid out at a design size in dp and scaled down to fit the
// frame, so focus moves on the design-size boxes.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gamepad/event.hpp"
#include "gpu2d/ui/scroll_bar.hpp"
#include "home_layout.hpp"

namespace opensu::ui {

/// One thing on the page: a pad button's chip, a strip chip (a setting, Clear, a Guide chord), or a
/// row of the bindings panel.
struct MappingItem {
    /// The controller's name for it, stable across refreshes.
    std::string id;
    /// The pad button whose place on the board this is; `None` puts it on the strip.
    gamepad::Button button{gamepad::Button::None};
    /// On the strip: kept at its right end, apart from the chords.
    bool trailing{false};
    /// Glyph keys of its button, or of a chord's two.
    std::vector<std::string> glyphs;
    std::string label;
    /// What it sends, or its setting, in words.
    std::string value;
    /// What it sends as glyph keys, when that is pad buttons.
    std::vector<std::string> valueGlyphs;
    /// Whether it sends something other than itself.
    bool changed{false};
    /// Whether the level it is shown at sets it (on the board, any level does), rather than one
    /// under it.
    bool own{false};
    /// Where what it sends comes from, for the note line while it is focused: "Cross, set for
    /// FinalBurn Neo". Empty for an item that is not a mapping.
    std::string source;
    /// A chord's two buttons, the held one first; `None` for anything else.
    std::array<gamepad::Button, 2> chord{gamepad::Button::None, gamepad::Button::None};
    /// A panel row's second line: which level decides, or what the row adds.
    std::string origin;
    /// A panel row that names what the rows under it are; not focusable.
    bool heading{false};
    /// A panel row that adds an override: its label, the level, in place of what is sent.
    bool adds{false};
    /// A panel row whose x (X) removes what its level sets.
    bool removable{false};
    /// A panel row whose Off (Y) makes the button or chord do nothing at its level.
    bool turnsOff{false};

    bool operator==(const MappingItem&) const = default;
};

/// A choice's tab when it is on every tab (Remove).
inline constexpr std::size_t everyTab = std::numeric_limits<std::size_t>::max();

/// One tile of the picker.
struct MappingChoice {
    /// Drawn on the tile; a tile without glyphs shows its label.
    std::vector<std::string> glyphs;
    std::string label;
    /// Tiles of one group are kept together on a line where they fit.
    std::size_t group{0};
    /// A word tile twice as wide, for a long label.
    bool wide{false};
    /// The tab it is on, or `everyTab`.
    std::size_t tab{0};

    bool operator==(const MappingChoice&) const = default;
};

/// What the picker offers for the focused item.
struct MappingPick {
    /// The header's glyphs, the source button or chord; without any it shows `label`.
    std::vector<std::string> glyphs;
    std::string label;
    std::vector<MappingChoice> choices;
    /// The choice focused first, its tab the one shown first; marked when it is in force.
    std::size_t current{0};
    /// The tabs' names, LB and RB stepping them; one tab or none shows no tabs.
    std::vector<std::string> tabs{};
    /// Whether `current` is what the item does now, rather than where a new one starts.
    bool inForce{true};
};

/// Whether `choice` shows on tab `tab`.
[[nodiscard]] constexpr bool onTab(const MappingChoice& choice, std::size_t tab) noexcept {
    return choice.tab == tab || choice.tab == everyTab;
}

/// Which side of its chip a callout is on.
enum class CalloutSide : std::uint8_t {
    Left,
    Right,
    Above,
    Below,
    /// A strip chip writes what it does inside itself.
    Inside,
};

/// An item's chip and its callout, at `MappingPage::items()` index.
struct MappingSlot {
    Rect chip;
    Rect callout;
    CalloutSide side{CalloutSide::Inside};
};

/// The controller the board's buttons are laid out on.
enum class MappingPad : std::uint8_t {
    Gamepad,
    /// A screen between two grips, the left stick over the d-pad (the ROG Ally).
    Handheld,
};

/// The picker beside the focused chip.
struct MappingPopover {
    /// The topmost modal over the card (a tabbed picker), the backdrop under it and the card's
    /// hints in it; a small picker beside its chip is a popover on the card.
    bool modal{false};
    Rect box;
    Rect header;
    /// One per tab, down the left side; none without tabs.
    std::vector<Rect> tabs;
    /// The tiles' window; tiles outside it are scrolled away.
    Rect body;
    /// One per choice; empty for a choice on another tab.
    std::vector<Rect> tiles;
    /// The scroll bar's track, beside the body, and how far the tiles are scrolled, in pixels.
    Rect track;
    gpu2d::ui::ScrollSpan scroll;
};

/// The bindings panel's rows and the one kept in view.
struct MappingPanelRows {
    std::span<const MappingItem> rows;
    std::size_t focus{0};
};

/// The focused button's bindings, right of the board.
struct MappingPanel {
    Rect box;
    /// The button's glyph and name.
    Rect header;
    /// The rows' window; rows outside it are scrolled away.
    Rect body;
    /// One per row, a heading lower than a binding, scrolled to the focused one.
    std::vector<Rect> rows;
    /// In each row, at its right end: the x of a removable one, and Off of one that turns off;
    /// empty where a row has none.
    std::vector<Rect> removes;
    std::vector<Rect> offs;
};

/// The card and its parts in pixels.
struct MappingLayout {
    /// Pixels per design dp; every size the painter draws scales with it.
    float unit{};
    /// Pixels per design dp of the title, the note, the hints and the bindings panel: `unit`, or
    /// the screen's own where the panel is under the board.
    float words{};
    Rect card;
    float radius{};
    Rect title;
    Rect note;
    Rect board;
    /// The square the pad's drawing (`padDrawing`) fills, the board across its middle.
    Rect drawing;
    /// One per item, the strip's scrolling chips scrolled to the focused one.
    std::vector<MappingSlot> slots;
    /// The strip's scrolling chips scroll inside this.
    Rect chordWindow;
    /// The line the button hints stand on.
    Rect hints;
    std::optional<MappingPopover> popover;
    /// Only on a page with the bindings panel.
    std::optional<MappingPanel> panel;
};

/// The chips of `items` at design size, unscrolled: what focus moves over on the board.
[[nodiscard]] std::vector<Rect> mappingFocusBoxes(const std::vector<MappingItem>& items,
                                                  MappingPad pad);
/// The drawing of `pad` under the assets folder.
[[nodiscard]] std::string_view padDrawing(MappingPad pad) noexcept;
/// The tiles of `pick`'s tab `tab` at design size, unscrolled, one per choice and empty for a
/// choice on another tab: what focus moves over in the picker.
[[nodiscard]] std::vector<Rect> pickerFocusBoxes(const MappingPick& pick, std::size_t tab);

/// The page for `items` with `focus` in view and, when `pick` is set, its picker beside the
/// focused chip on tab `tab` with `choice` in view and, when `panel` is set, the bindings panel
/// right of the board (the card wider for it) or, in a frame taller than wide, under it, in `frame`
/// at `dp` pixels per dp.
[[nodiscard]] MappingLayout layoutMapping(const std::vector<MappingItem>& items, MappingPad pad,
                                          std::size_t focus, const MappingPick* pick,
                                          std::size_t tab, std::size_t choice,
                                          const std::optional<MappingPanelRows>& panel,
                                          const Rect& frame, float dp);

} // namespace opensu::ui
