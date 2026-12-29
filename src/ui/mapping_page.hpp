// mapping_page — the button mapping editor: a card over the details page or the Settings screen,
// titled with whose mapping it is, with a line saying where the focused button's output comes
// from, or why it cannot be changed. Under it a controller board, each pad button a chip in its
// place with what it does in the end beside it, and a strip of settings (Steam Input, the gyro
// mouse's speed, Clear for each level that sets anything). A page of button mappings has a
// bindings panel right of the board, or under it on a screen taller than wide: for the focused
// button, rows under headings (each level's overrides, Add override, Add chord), a row with the
// buttons that take its override away and turn it off; A on a button moves focus into it. The
// editor fills the panel
// (`showPanel`). Picking an output opens a popover of tiles next to the focused chip; adding a
// chord dims the board and asks for it. Focus moves spatially on the layout at its design size
// (`mapping_board_layout`), the d-pad and the face buttons as the diamonds they are. iiSU has no
// mapping editor; the card follows its context menu's look. Pure state, tested without a window;
// `MappingPagePainter` draws it and `app::MappingEditor` fills and acts on it.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "grid_focus.hpp"
#include "mapping_board_layout.hpp"

namespace opensu::ui {

/// What the page asks of the pad now.
enum class MappingMode : std::uint8_t {
    /// The direction buttons move over the board and the strip.
    Board,
    /// The direction buttons move over the picker's tiles.
    Picking,
    /// A chord is being held.
    Listening,
    /// Up and down move over the focused button's bindings in the panel.
    Panel,
};

/// What a press on the page asks for.
enum class MappingPress : std::uint8_t {
    /// Nothing is there to press.
    Nothing,
    /// The focus moved there, or the tab showed; no more.
    Focused,
    /// The focus moved there and A on it is asked for.
    Accept,
    /// The focus moved to a panel row whose x was pressed: X on it.
    Remove,
    /// The focus moved to a panel row whose Off was pressed: Y on it.
    TurnOff,
    /// Beside the card or the picker, or while a chord is listened for: B.
    Back,
};

class MappingPage {
  public:
    /// Opens focused on the first board button, with the bindings panel when `panel` is set.
    void open(std::string title, std::vector<MappingItem> items, std::string note,
              bool panel = false);
    void close() noexcept {
        open_ = false;
        mode_ = MappingMode::Board;
        opener_ = MappingMode::Board;
    }
    [[nodiscard]] bool isOpen() const noexcept {
        return open_;
    }

    /// The controller the board draws, a gamepad until told.
    void drawOn(MappingPad pad) noexcept {
        pad_ = pad;
    }
    [[nodiscard]] MappingPad pad() const noexcept {
        return pad_;
    }

    /// Shows `items` and `note` in place of the ones shown, keeping the focused item (by id) where
    /// it still is.
    void refresh(std::vector<MappingItem> items, std::string note);

    [[nodiscard]] const std::string& title() const noexcept {
        return title_;
    }
    [[nodiscard]] const std::string& note() const noexcept {
        return note_;
    }
    /// The note line as it reads now: the focused item's source on the board or in its panel,
    /// else the note.
    [[nodiscard]] const std::string& noteShown() const noexcept;

    [[nodiscard]] const std::vector<MappingItem>& items() const noexcept {
        return items_;
    }
    [[nodiscard]] std::size_t focus() const noexcept {
        return focus_;
    }
    /// The focused item, or null when there is none.
    [[nodiscard]] const MappingItem* focused() const;
    [[nodiscard]] MappingMode mode() const noexcept {
        return mode_;
    }
    /// "board", "panel", "picking" or "listening", or empty while closed: what the control channel
    /// reports.
    [[nodiscard]] std::string_view state() const noexcept;
    /// The focused item's id, the focused panel row's while in the panel, or the focused choice's
    /// label while picking: what the control channel reports.
    [[nodiscard]] std::string_view focusName() const noexcept;

    /// Moves focus to the nearest item, or tile while picking, `direction`'s way; reports whether
    /// it moved.
    bool move(Direction direction);

    /// A press at `at` of the page laid out in `frame` at `dp`: focuses what is there. A row or
    /// tile cut by its window's edge only comes into view.
    MappingPress press(gpu2d::Point at, const Rect& frame, float dp);
    /// Scrolls the picker's tiles, or the bindings under the board, a line up or down, the focus
    /// going along; false at the end.
    bool scroll(Direction direction, const Rect& frame, float dp);

    /// Focuses the item `id`, as a probe goes to it; false when the page has none.
    bool focusItem(std::string_view id);

    [[nodiscard]] bool hasPanel() const noexcept {
        return panel_;
    }
    /// Shows `rows` in the bindings panel, the focused board button's, keeping the focused row (by
    /// id) where it still is; none off a board button.
    void showPanel(std::vector<MappingItem> rows);
    [[nodiscard]] const std::vector<MappingItem>& panelRows() const noexcept {
        return panelRows_;
    }
    /// The panel row focused, an index into `panelRows()`.
    [[nodiscard]] std::size_t panelFocus() const noexcept {
        return panelFocus_;
    }
    /// The panel row focused while in the panel, or picking or listening from it; null otherwise.
    [[nodiscard]] const MappingItem* panelItem() const;
    /// Moves focus into the focused button's bindings, on row `id`, else their first; false when it
    /// has none.
    bool openPanel(std::string_view id = {});
    /// Back to the board from the panel.
    void closePanel() noexcept;
    /// Focuses the panel row `id`; false when the panel shown has none.
    bool focusPanelRow(std::string_view id);

    /// Opens the picker for the focused item, on the tab of the choice in force.
    void pick(MappingPick pick);
    [[nodiscard]] const MappingPick& picker() const noexcept {
        return pick_;
    }
    /// The focused choice, an index into `picker().choices`.
    [[nodiscard]] std::size_t choice() const noexcept {
        return choice_;
    }
    /// The picker's tab shown.
    [[nodiscard]] std::size_t tab() const noexcept {
        return tab_;
    }
    /// The tab shown's name, or empty when the picker has no tabs: what the control channel
    /// reports.
    [[nodiscard]] std::string_view tabName() const noexcept;
    /// Shows the tab `step` places on, stopping at the ends, focused on its first tile; reports
    /// whether it moved.
    bool stepTab(int step);
    /// Shows the tab named `name`; reports whether the picker has it.
    bool showTab(std::string_view name);
    /// Focuses the picker's tile labelled `label` on the tab shown; false when it has none.
    bool focusChoice(std::string_view label);
    /// Listens for a chord: the board dims under `prompt`.
    void listen(std::string prompt);
    [[nodiscard]] const std::string& prompt() const noexcept {
        return prompt_;
    }
    /// Back from the picker or from listening to where it was opened: the board or the panel.
    void back(std::string note);

    [[nodiscard]] MappingLayout layout(const Rect& frame, float dp) const;

  private:
    /// The board item a diamond (the d-pad's or the face buttons') reaches from the focused one
    /// `direction`'s way: the one at that point of it.
    [[nodiscard]] std::optional<std::size_t> diamondStep(Direction direction) const;
    /// A press at `at` while the picker is up, laid out as `popover`.
    MappingPress pressPicker(gpu2d::Point at, const MappingPopover& popover);
    /// Shows tab `tab`, focused on its first tile.
    void showTabAt(std::size_t tab);

    std::string title_;
    std::string note_;
    std::vector<MappingItem> items_;
    MappingPad pad_{MappingPad::Gamepad};
    std::size_t focus_{0};
    MappingMode mode_{MappingMode::Board};
    MappingPick pick_;
    std::size_t tab_{0};
    std::size_t choice_{0};
    std::string prompt_;
    std::vector<MappingItem> panelRows_;
    std::size_t panelFocus_{0};
    /// Where `back` returns to.
    MappingMode opener_{MappingMode::Board};
    bool panel_{false};
    bool open_{false};
};

} // namespace opensu::ui
