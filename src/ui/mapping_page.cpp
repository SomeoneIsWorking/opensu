#include "mapping_page.hpp"

#include <algorithm>
#include <optional>

#include "gpu2d/ui/focus.hpp"
#include "paint.hpp"

namespace opensu::ui {

void MappingPage::open(std::string title, std::vector<MappingItem> items, std::string note,
                       bool panel) {
    title_ = std::move(title);
    panel_ = panel;
    panelFocus_ = 0;
    opener_ = MappingMode::Board;
    items_ = std::move(items);
    note_ = std::move(note);
    const auto button = std::ranges::find_if(items_, [](const MappingItem& item) {
        return item.button != gamepad::Button::None;
    });
    focus_ = button == items_.end() ? 0 : static_cast<std::size_t>(button - items_.begin());
    mode_ = MappingMode::Board;
    pick_ = {};
    tab_ = 0;
    prompt_.clear();
    open_ = true;
}

void MappingPage::refresh(std::vector<MappingItem> items, std::string note) {
    const std::string id = focused() != nullptr ? focused()->id : std::string{};
    const bool inPanel = mode_ == MappingMode::Panel || opener_ == MappingMode::Panel;
    const MappingItem* row = panelItem();
    const std::string rowId = row != nullptr ? row->id : std::string{panelChordId};
    items_ = std::move(items);
    note_ = std::move(note);
    const auto same = std::ranges::find(items_, id, &MappingItem::id);
    if (same != items_.end()) {
        focus_ = static_cast<std::size_t>(same - items_.begin());
    } else if (!items_.empty()) {
        focus_ = std::min(focus_, items_.size() - 1);
    } else {
        focus_ = 0;
    }
    const std::vector<std::size_t> rows = panelRows();
    if (inPanel && !focusPanelRow(rowId)) {
        panelFocus_ = rows.empty() ? 0 : std::min(panelFocus_, rows.size() - 1);
    }
    if (rows.empty() && mode_ == MappingMode::Panel) {
        mode_ = MappingMode::Board;
    }
}

const std::string& MappingPage::noteShown() const noexcept {
    const MappingItem* item = mode_ == MappingMode::Panel ? panelItem() : focused();
    const bool shown = mode_ == MappingMode::Board || mode_ == MappingMode::Panel;
    return shown && item != nullptr && !item->source.empty() ? item->source : note_;
}

void MappingPage::showLevels(std::vector<std::string> names, std::size_t edited) {
    levels_ = std::move(names);
    level_ = levels_.empty() ? 0 : std::min(edited, levels_.size() - 1);
}

std::string_view MappingPage::levelName() const noexcept {
    return open_ && level_ < levels_.size() ? std::string_view{levels_[level_]}
                                            : std::string_view{};
}

std::string_view MappingPage::state() const noexcept {
    if (!open_) {
        return {};
    }
    switch (mode_) {
    case MappingMode::Board:
        return "board";
    case MappingMode::Picking:
        return "picking";
    case MappingMode::Listening:
        return "listening";
    case MappingMode::Panel:
        return "panel";
    }
    return {};
}

std::string_view MappingPage::focusName() const noexcept {
    if (!open_) {
        return {};
    }
    if (mode_ == MappingMode::Picking) {
        return choice_ < pick_.choices.size() ? std::string_view{pick_.choices[choice_].label}
                                              : std::string_view{};
    }
    if (mode_ == MappingMode::Panel) {
        const MappingItem* row = panelItem();
        return row != nullptr ? std::string_view{row->id} : panelChordId;
    }
    return focus_ < items_.size() ? std::string_view{items_[focus_].id} : std::string_view{};
}

const MappingItem* MappingPage::focused() const {
    return focus_ < items_.size() ? &items_[focus_] : nullptr;
}

std::vector<std::size_t> MappingPage::panelRows() const {
    const MappingItem* button = focused();
    if (!panel_ || button == nullptr || button->button == gamepad::Button::None) {
        return {};
    }
    std::vector<std::size_t> rows{focus_};
    for (std::size_t i = 0; i < items_.size(); ++i) {
        if (std::ranges::find(items_[i].chord, button->button) != items_[i].chord.end()) {
            rows.push_back(i);
        }
    }
    rows.push_back(panelChordRow);
    return rows;
}

const MappingItem* MappingPage::panelItem() const {
    if (mode_ != MappingMode::Panel && opener_ != MappingMode::Panel) {
        return nullptr;
    }
    const std::vector<std::size_t> rows = panelRows();
    if (panelFocus_ >= rows.size() || rows[panelFocus_] == panelChordRow) {
        return nullptr;
    }
    return &items_[rows[panelFocus_]];
}

bool MappingPage::openPanel() {
    if (mode_ != MappingMode::Board || panelRows().empty()) {
        return false;
    }
    mode_ = MappingMode::Panel;
    panelFocus_ = 0;
    return true;
}

void MappingPage::closePanel() noexcept {
    if (mode_ == MappingMode::Panel) {
        mode_ = MappingMode::Board;
    }
    opener_ = MappingMode::Board;
}

bool MappingPage::focusPanelRow(std::string_view id) {
    const std::vector<std::size_t> rows = panelRows();
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const bool chordRow = rows[i] == panelChordRow;
        if ((chordRow && id == panelChordId) || (!chordRow && items_[rows[i]].id == id)) {
            panelFocus_ = i;
            return true;
        }
    }
    return false;
}

MappingLayout MappingPage::layout(const Rect& frame, float dp) const {
    std::optional<MappingPanelRows> panel;
    if (panel_) {
        panel = MappingPanelRows{panelRows().size(), panelFocus_};
    }
    return layoutMapping(items_, focus_, mode_ == MappingMode::Picking ? &pick_ : nullptr, tab_,
                         choice_, levels_.size(), panel, frame, dp);
}

bool MappingPage::move(Direction direction) {
    if (mode_ == MappingMode::Listening) {
        return false;
    }
    if (mode_ == MappingMode::Panel) {
        const std::size_t rows = panelRows().size();
        if (direction == Direction::Up && panelFocus_ > 0) {
            --panelFocus_;
            return true;
        }
        if (direction == Direction::Down && panelFocus_ + 1 < rows) {
            ++panelFocus_;
            return true;
        }
        return false;
    }
    const bool picking = mode_ == MappingMode::Picking;
    const std::vector<Rect> laid =
        picking ? pickerFocusBoxes(pick_, tab_) : mappingFocusBoxes(items_);
    std::size_t& at = picking ? choice_ : focus_;
    if (at >= laid.size()) {
        return false;
    }
    // Only the tiles on the tab shown: the others have no box.
    std::vector<std::size_t> shown;
    std::vector<gpu2d::Rect> boxes;
    for (std::size_t i = 0; i < laid.size(); ++i) {
        if (!picking || laid[i].width > 0.0f) {
            shown.push_back(i);
            boxes.push_back(onCanvas(laid[i]));
        }
    }
    const auto from = std::ranges::find(shown, at);
    if (from == shown.end()) {
        return false;
    }
    const std::optional<std::size_t> next = gpu2d::ui::nearestInDirection(
        boxes, boxes[static_cast<std::size_t>(from - shown.begin())], direction);
    if (!next) {
        return false;
    }
    at = shown[*next];
    return true;
}

bool MappingPage::focusItem(std::string_view id) {
    const auto found = std::ranges::find(items_, id, &MappingItem::id);
    if (found == items_.end()) {
        return false;
    }
    focus_ = static_cast<std::size_t>(found - items_.begin());
    return true;
}

void MappingPage::pick(MappingPick pick) {
    pick_ = std::move(pick);
    choice_ = pick_.choices.empty() ? 0 : std::min(pick_.current, pick_.choices.size() - 1);
    const std::size_t tab = choice_ < pick_.choices.size() ? pick_.choices[choice_].tab : 0;
    tab_ = tab == everyTab || tab >= pick_.tabs.size() ? 0 : tab;
    if (mode_ == MappingMode::Board || mode_ == MappingMode::Panel) {
        opener_ = mode_;
    }
    mode_ = MappingMode::Picking;
}

std::string_view MappingPage::tabName() const noexcept {
    if (!open_ || mode_ != MappingMode::Picking || pick_.tabs.size() < 2) {
        return {};
    }
    return pick_.tabs[tab_];
}

void MappingPage::showTabAt(std::size_t tab) {
    tab_ = tab;
    const auto first = std::ranges::find_if(pick_.choices, [tab](const MappingChoice& choice) {
        return onTab(choice, tab);
    });
    choice_ =
        first == pick_.choices.end() ? 0 : static_cast<std::size_t>(first - pick_.choices.begin());
}

bool MappingPage::stepTab(int step) {
    if (mode_ != MappingMode::Picking || pick_.tabs.size() < 2) {
        return false;
    }
    const auto last = static_cast<int>(pick_.tabs.size()) - 1;
    const int next = std::clamp(static_cast<int>(tab_) + step, 0, last);
    if (next == static_cast<int>(tab_)) {
        return false;
    }
    showTabAt(static_cast<std::size_t>(next));
    return true;
}

bool MappingPage::showTab(std::string_view name) {
    if (mode_ != MappingMode::Picking || pick_.tabs.size() < 2) {
        return false;
    }
    const auto found = std::ranges::find(pick_.tabs, name);
    if (found == pick_.tabs.end()) {
        return false;
    }
    showTabAt(static_cast<std::size_t>(found - pick_.tabs.begin()));
    return true;
}

bool MappingPage::focusChoice(std::string_view label) {
    if (mode_ != MappingMode::Picking) {
        return false;
    }
    for (std::size_t i = 0; i < pick_.choices.size(); ++i) {
        if (pick_.choices[i].label == label && onTab(pick_.choices[i], tab_)) {
            choice_ = i;
            return true;
        }
    }
    return false;
}

void MappingPage::listen(std::string prompt) {
    prompt_ = std::move(prompt);
    if (mode_ == MappingMode::Board || mode_ == MappingMode::Panel) {
        opener_ = mode_;
    }
    mode_ = MappingMode::Listening;
}

void MappingPage::back(std::string note) {
    note_ = std::move(note);
    mode_ = opener_ == MappingMode::Panel && !panelRows().empty() ? MappingMode::Panel
                                                                  : MappingMode::Board;
    opener_ = MappingMode::Board;
    pick_ = {};
    tab_ = 0;
    prompt_.clear();
}

} // namespace opensu::ui
