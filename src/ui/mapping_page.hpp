// mapping_page — the button mapping editor: a card over the details page or the Settings screen,
// titled with whose mapping it is, the levels it can be set at as tabs beside the title (All
// games, a console, an emulator, the game; LB and RB pick the one edited), with a line saying
// where the focused button's output comes from, or what the level is or why it cannot be changed.
// Under it a controller board, each pad button a chip in its place with what it sends beside it,
// and a strip of the game chords, Add chord, Steam Input and Reset. A page of button mappings has a
// bindings panel right of the board: the focused button's output and each chord it is in, and
// Chord to make one with it; A on a button moves focus into it. Picking an output opens a
// popover of tiles next to the focused chip; adding a chord dims the board and asks for it. Focus
// moves spatially on the layout at its design size (`mapping_board_layout`). iiSU has no mapping
// editor; the card follows its context menu's look. Pure state, tested without a window;
// `MappingPagePainter` draws it and `app::MappingEditor` fills and acts on it.
#pragma once

#include <cstddef>
#include <cstdint>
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

/// The panel row that makes a chord with the button, after its bindings.
inline constexpr std::size_t panelChordRow = static_cast<std::size_t>(-1);
/// That row's name, as the control channel reports and picks it.
inline constexpr std::string_view panelChordId = "withChord";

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

    /// Shows `items` and `note` in place of the ones shown, keeping the focused item (by id) where
    /// it still is.
    void refresh(std::vector<MappingItem> items, std::string note);

    [[nodiscard]] const std::string& title() const noexcept {
        return title_;
    }
    [[nodiscard]] const std::string& note() const noexcept {
        return note_;
    }
    /// The note line as it reads now: the focused item's source on the board, else the note.
    [[nodiscard]] const std::string& noteShown() const noexcept;

    /// The levels the page can set, least specific first, and the one edited.
    void showLevels(std::vector<std::string> names, std::size_t edited);
    [[nodiscard]] const std::vector<std::string>& levels() const noexcept {
        return levels_;
    }
    [[nodiscard]] std::size_t level() const noexcept {
        return level_;
    }
    /// The level edited's name, or empty while closed: what the control channel reports.
    [[nodiscard]] std::string_view levelName() const noexcept;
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

    /// Focuses the item `id`, as a probe goes to it; false when the page has none.
    bool focusItem(std::string_view id);

    [[nodiscard]] bool hasPanel() const noexcept {
        return panel_;
    }
    /// The bindings panel's rows for the focused board button, as `items()` indices: its own item,
    /// each chord it is in, then `panelChordRow`. Empty without a panel or off a board button.
    [[nodiscard]] std::vector<std::size_t> panelRows() const;
    /// The panel row focused, an index into `panelRows()`.
    [[nodiscard]] std::size_t panelFocus() const noexcept {
        return panelFocus_;
    }
    /// The item of the panel row focused; null on the Chord row or out of the panel.
    [[nodiscard]] const MappingItem* panelItem() const;
    /// Moves focus into the focused button's bindings, on its first row; false when it has none.
    bool openPanel();
    /// Back to the board from the panel.
    void closePanel() noexcept;
    /// Focuses the panel row `id` (an item's id, or `panelChordId`); false when the panel shown has
    /// none.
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
    /// Shows tab `tab`, focused on its first tile.
    void showTabAt(std::size_t tab);

    std::string title_;
    std::string note_;
    std::vector<MappingItem> items_;
    std::size_t focus_{0};
    MappingMode mode_{MappingMode::Board};
    MappingPick pick_;
    std::size_t tab_{0};
    std::size_t choice_{0};
    std::string prompt_;
    std::vector<std::string> levels_;
    std::size_t level_{0};
    std::size_t panelFocus_{0};
    /// Where `back` returns to.
    MappingMode opener_{MappingMode::Board};
    bool panel_{false};
    bool open_{false};
};

} // namespace opensu::ui
