#include "shelf_panel_screen.hpp"

#include <algorithm>

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;

/// The panel's width, in dp: Quick settings'.
constexpr float panelDp = 360.0f;
constexpr const char* refreshId = "shelfPanel/refresh";

} // namespace

std::optional<std::uint64_t> ShelfPanelScreen::revision() const {
    return seen_(options_.rowsFor(section_));
}

std::unique_ptr<tk::Widget> ShelfPanelScreen::build(const tk::Theme& theme) {
    const tk::Spacing& spacing = theme.spacing;
    auto root = std::make_unique<tk::Backdrop>();
    root->pad(tk::Insets::all(spacing.pad * 1.5f)).space(spacing.pad);
    root->add<tk::Label>(title(), tk::TextRole::Title);
    tk::ScrollView& scroll = root->add<tk::ScrollView>("shelfPanel/rows");
    scroll.grow();
    tk::Column& rows = scroll.content<tk::Column>();
    rows.space(spacing.gap);
    for (const ui::SettingsRow& row : options_.rowsFor(section_)) {
        ui::addRow(rows, row, *this);
    }
    rows.add<tk::Item>(refreshId, tk::Item::Text{"Refresh the library", "List every store again"})
        .onPress([this] {
            if (refresh_) {
                refresh_();
            }
        });
    rows.add<tk::Spacer>();
    root->add<tk::HintBar>();
    return root;
}

gpu2d::Rect ShelfPanelScreen::area(const gpu2d::Rect& viewport, const tk::Theme& theme) const {
    const float width = std::min(viewport.width, theme.px(panelDp + theme.spacing.pad * 3.0f));
    return gpu2d::Rect{viewport.x + viewport.width - width, viewport.y, width, viewport.height};
}

void ShelfPanelScreen::paintBackdrop(tk::Painter& painter, const gpu2d::Rect& viewport) const {
    tk::paintScrim(painter, viewport);
}

bool ShelfPanelScreen::act(tk::Action action, tk::ActContext& context) {
    // Select opened it, and closes it again.
    if (action == tk::Action::Options || action == tk::Action::Menu) {
        context.pop();
        return true;
    }
    return false;
}

std::vector<tk::Hint> ShelfPanelScreen::hints() const {
    return {tk::Hint{{tk::Action::Back}, "Close"}};
}

std::string ShelfPanelScreen::initialFocus() const {
    const std::vector<ui::SettingsRow> rows = options_.rowsFor(section_);
    const auto first = std::ranges::find_if(rows, [](const ui::SettingsRow& row) {
        return row.kind != ui::RowKind::Heading;
    });
    return first == rows.end() ? std::string{refreshId} : first->id;
}

void ShelfPanelScreen::run(const std::string& id, int step) {
    options_.run(id, step);
}

void ShelfPanelScreen::setLevel(const std::string& id, int level) {
    options_.setLevel(id, level);
}

} // namespace opensu::app
