#include "mapping_page.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>

#include "gpu2d/ui/focus.hpp"
#include "paint.hpp"

namespace opensu::ui {
namespace {

bool holds(const Rect& area, Point at) noexcept {
    return at.x >= area.x && at.x < area.right() && at.y >= area.y && at.y < area.bottom();
}

/// Whether `line` lies whole in `body`, a pixel of rounding aside.
bool within(const Rect& body, const Rect& line) noexcept {
    return line.y >= body.y - 1.0f && line.bottom() <= body.bottom() + 1.0f;
}

} // namespace

void MappingPage::open(std::string title, std::vector<MappingItem> items, std::string note,
                       bool panel) {
    title_ = std::move(title);
    panel_ = panel;
    panelRows_.clear();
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
}

void MappingPage::showPanel(std::vector<MappingItem> rows) {
    const std::string id =
        panelFocus_ < panelRows_.size() ? panelRows_[panelFocus_].id : std::string{};
    panelRows_ = panel_ ? std::move(rows) : std::vector<MappingItem>{};
    if (!focusPanelRow(id)) {
        panelFocus_ = panelRows_.empty() ? 0 : std::min(panelFocus_, panelRows_.size() - 1);
        while (panelFocus_ < panelRows_.size() && panelRows_[panelFocus_].heading) {
            ++panelFocus_;
        }
    }
    if (panelFocus_ >= panelRows_.size() && mode_ == MappingMode::Panel) {
        mode_ = MappingMode::Board;
        panelFocus_ = 0;
    }
}

const std::string& MappingPage::noteShown() const noexcept {
    const MappingItem* item = focused();
    const bool shown = mode_ == MappingMode::Board || mode_ == MappingMode::Panel;
    return shown && item != nullptr && !item->source.empty() ? item->source : note_;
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
        return row != nullptr ? std::string_view{row->id} : std::string_view{};
    }
    return focus_ < items_.size() ? std::string_view{items_[focus_].id} : std::string_view{};
}

const MappingItem* MappingPage::focused() const {
    return focus_ < items_.size() ? &items_[focus_] : nullptr;
}

const MappingItem* MappingPage::panelItem() const {
    if (mode_ != MappingMode::Panel && opener_ != MappingMode::Panel) {
        return nullptr;
    }
    return panelFocus_ < panelRows_.size() ? &panelRows_[panelFocus_] : nullptr;
}

bool MappingPage::openPanel(std::string_view id) {
    const auto first = std::ranges::find(panelRows_, false, &MappingItem::heading);
    if (mode_ != MappingMode::Board || first == panelRows_.end()) {
        return false;
    }
    mode_ = MappingMode::Panel;
    if (!focusPanelRow(id)) {
        panelFocus_ = static_cast<std::size_t>(first - panelRows_.begin());
    }
    return true;
}

void MappingPage::closePanel() noexcept {
    if (mode_ == MappingMode::Panel) {
        mode_ = MappingMode::Board;
    }
    opener_ = MappingMode::Board;
}

bool MappingPage::focusPanelRow(std::string_view id) {
    for (std::size_t i = 0; i < panelRows_.size(); ++i) {
        if (!panelRows_[i].heading && !id.empty() && panelRows_[i].id == id) {
            panelFocus_ = i;
            return true;
        }
    }
    return false;
}

MappingLayout MappingPage::layout(const Rect& frame, float dp) const {
    std::optional<MappingPanelRows> panel;
    if (panel_) {
        panel = MappingPanelRows{panelRows_, panelFocus_};
    }
    return layoutMapping(items_, pad_, focus_, mode_ == MappingMode::Picking ? &pick_ : nullptr,
                         tab_, choice_, panel, frame, dp);
}

bool MappingPage::move(Direction direction) {
    if (mode_ == MappingMode::Listening) {
        return false;
    }
    if (mode_ == MappingMode::Panel) {
        if (direction != Direction::Up && direction != Direction::Down) {
            return false;
        }
        const int step = direction == Direction::Up ? -1 : 1;
        for (auto at = static_cast<std::ptrdiff_t>(panelFocus_) + step;
             at >= 0 && at < static_cast<std::ptrdiff_t>(panelRows_.size()); at += step) {
            if (!panelRows_[static_cast<std::size_t>(at)].heading) {
                panelFocus_ = static_cast<std::size_t>(at);
                return true;
            }
        }
        return false;
    }
    const bool picking = mode_ == MappingMode::Picking;
    if (!picking) {
        if (const std::optional<std::size_t> next = diamondStep(direction)) {
            focus_ = *next;
            return true;
        }
    }
    const std::vector<Rect> laid =
        picking ? pickerFocusBoxes(pick_, tab_) : mappingFocusBoxes(items_, pad_);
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

MappingPress MappingPage::press(Point at, const Rect& frame, float dp) {
    if (!open_) {
        return MappingPress::Nothing;
    }
    if (mode_ == MappingMode::Listening) {
        return MappingPress::Back;
    }
    const MappingLayout laid = layout(frame, dp);
    if (laid.popover) {
        return pressPicker(at, *laid.popover);
    }
    if (!holds(laid.card, at)) {
        closePanel();
        return MappingPress::Back;
    }
    if (laid.panel && holds(laid.panel->body, at)) {
        for (std::size_t i = 0; i < laid.panel->rows.size(); ++i) {
            if (!panelRows_[i].heading && holds(laid.panel->rows[i], at)) {
                panelFocus_ = i;
                mode_ = MappingMode::Panel;
                if (!within(laid.panel->body, laid.panel->rows[i])) {
                    return MappingPress::Focused;
                }
                return holds(laid.panel->removes[i], at) ? MappingPress::Remove
                       : holds(laid.panel->offs[i], at)  ? MappingPress::TurnOff
                                                         : MappingPress::Accept;
            }
        }
        return MappingPress::Nothing;
    }
    for (std::size_t i = 0; i < laid.slots.size(); ++i) {
        const MappingSlot& slot = laid.slots[i];
        const bool callout = slot.side != CalloutSide::Inside && holds(slot.callout, at);
        if (callout || holds(slot.chip, at)) {
            closePanel();
            focus_ = i;
            // A button's bindings show beside the board: a press there goes on in them.
            const bool bindings = panel_ && items_[i].button != gamepad::Button::None;
            return bindings ? MappingPress::Focused : MappingPress::Accept;
        }
    }
    return MappingPress::Nothing;
}

MappingPress MappingPage::pressPicker(Point at, const MappingPopover& popover) {
    if (!holds(popover.box, at)) {
        return MappingPress::Back;
    }
    for (std::size_t i = 0; i < popover.tabs.size(); ++i) {
        if (holds(popover.tabs[i], at)) {
            showTabAt(i);
            return MappingPress::Focused;
        }
    }
    if (!holds(popover.body, at)) {
        return MappingPress::Nothing;
    }
    for (std::size_t i = 0; i < popover.tiles.size(); ++i) {
        if (holds(popover.tiles[i], at)) {
            choice_ = i;
            return within(popover.body, popover.tiles[i]) ? MappingPress::Accept
                                                          : MappingPress::Focused;
        }
    }
    return MappingPress::Nothing;
}

bool MappingPage::scroll(Direction direction, const Rect& frame, float dp) {
    const bool picking = mode_ == MappingMode::Picking;
    const MappingLayout laid = layout(frame, dp);
    if (!open_ || mode_ == MappingMode::Listening || (picking ? !laid.popover : !laid.panel)) {
        return false;
    }
    const std::vector<Rect>& lines = picking ? laid.popover->tiles : laid.panel->rows;
    const Rect& body = picking ? laid.popover->body : laid.panel->body;
    const bool down = direction == Direction::Down;
    // The lists scroll as far as shows the focus, which stands on the last line of a scrolled one:
    // down starts from that line.
    std::optional<std::size_t> last;
    bool cut = false;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (lines[i].width <= 0.0f || (!picking && panelRows_[i].heading)) {
            continue;
        }
        cut = cut || (down ? lines[i].bottom() > body.bottom() + 1.0f : lines[i].y < body.y - 1.0f);
        if (within(body, lines[i]) && (!last || lines[i].y > lines[*last].y)) {
            last = i;
        }
    }
    if (!cut || !last) {
        return false;
    }
    if (!picking) {
        mode_ = MappingMode::Panel;
    }
    if (down) {
        (picking ? choice_ : panelFocus_) = *last;
    }
    return move(direction);
}

std::optional<std::size_t> MappingPage::diamondStep(Direction direction) const {
    using gamepad::Button;
    // Each diamond's points: top, left, right, bottom.
    constexpr std::array<std::array<Button, 4>, 2> diamonds{{
        {Button::Up, Button::Left, Button::Right, Button::Down},
        {Button::Y, Button::X, Button::B, Button::A},
    }};
    const MappingItem* from = focused();
    if (from == nullptr || from->button == Button::None) {
        return std::nullopt;
    }
    const std::size_t point = direction == Direction::Up      ? 0
                              : direction == Direction::Left  ? 1
                              : direction == Direction::Right ? 2
                                                              : 3;
    for (const auto& diamond : diamonds) {
        if (std::ranges::find(diamond, from->button) == diamond.end() ||
            diamond[point] == from->button) {
            continue;
        }
        const auto to = std::ranges::find(items_, diamond[point], &MappingItem::button);
        if (to != items_.end()) {
            return static_cast<std::size_t>(to - items_.begin());
        }
    }
    return std::nullopt;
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
    mode_ = opener_ == MappingMode::Panel && panelFocus_ < panelRows_.size() ? MappingMode::Panel
                                                                             : MappingMode::Board;
    opener_ = MappingMode::Board;
    pick_ = {};
    tab_ = 0;
    prompt_.clear();
}

} // namespace opensu::ui
