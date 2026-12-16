#include "updates_pane.hpp"

#include <cstddef>
#include <vector>

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "ui/page_frame.hpp"
#include "ui/row_widgets.hpp"

namespace opensu::app {

namespace tk = gpu2d::ui;

void addUpdatesPane(tk::Container& body, const tk::Theme& theme, UpdatesController& controller) {
    const std::vector<ui::SettingsCategory>& tabs = controller.tabs();
    std::vector<tk::Tabs::Tab> labels;
    std::vector<std::string> keys;
    std::size_t chosen = 0;
    for (const ui::SettingsCategory& tab : tabs) {
        if (tab.id == controller.chosen()) {
            chosen = labels.size();
        }
        labels.push_back(tk::Tabs::Tab{tab.id, tab.label});
        keys.push_back(tab.id);
    }
    tk::Column& column = body.add<tk::Column>();
    column.grow();
    column.space(theme.spacing.gap);
    column
        .add<tk::Tabs>(
            std::string{updatesKindsId}, std::move(labels), chosen,
            [&controller, keys = std::move(keys)](std::size_t index) {
                controller.choose(keys[index]);
            },
            tk::Orientation::Horizontal)
        .space(theme.spacing.gap);
    const ui::SettingsCategory& shown = tabs[chosen];
    tk::List& list = ui::rowsPane(column, theme, "rows/" + shown.id);
    for (const ui::SettingsRow& row : shown.rows) {
        ui::addRow(list.rows(), row, controller);
    }
}

} // namespace opensu::app
