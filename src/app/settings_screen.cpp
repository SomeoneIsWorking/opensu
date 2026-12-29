#include "settings_screen.hpp"

#include <algorithm>
#include <cstddef>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "ui/icon_widgets.hpp"
#include "ui/page_frame.hpp"
#include "ui/row_widgets.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;

constexpr const char* tabsId = "categories";

/// The pane `category`'s rows are listed on, beside the side column or under the tabs.
void addRows(tk::Container& body, const tk::Theme& theme, const ui::SettingsCategory& category,
             SettingsController& controller) {
    tk::List& list = ui::rowsPane(body, theme, "rows/" + category.id);
    for (const ui::SettingsRow& row : category.rows) {
        ui::addRow(list.rows(), row, controller, controller.images());
    }
}

} // namespace

std::string SettingsScreen::tabId() const {
    return std::string{tabsId} + "/" + category_;
}

std::string SettingsScreen::categoryLabel() const {
    return label_;
}

std::optional<std::uint64_t> SettingsScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(controller_.revision(category_));
    out.add(std::string_view{category_});
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> SettingsScreen::build(const tk::Theme& theme) {
    const std::vector<ui::SettingsCategory>& categories = controller_.categories();
    std::vector<tk::Tabs::Tab> tabs;
    std::vector<std::string> keys;
    tabs.reserve(categories.size());
    keys.reserve(categories.size());
    std::size_t chosen = 0;
    for (const ui::SettingsCategory& category : categories) {
        if (category.id == category_) {
            chosen = tabs.size();
        }
        tabs.push_back(category.icon ? ui::markedTab(category.id, category.label,
                                                     controller_.images(), *category.icon)
                                     : tk::Tabs::Tab{category.id, category.label});
        keys.push_back(category.id);
    }
    category_ = categories[chosen].id;
    label_ = categories[chosen].label;

    ui::TabbedPage page = ui::tabbedPage(theme, chrome_, tabsId, std::move(tabs), chosen,
                                         [this, keys = std::move(keys)](std::size_t index) {
                                             category_ = keys[index];
                                         });
    addRows(*page.body, theme, categories[chosen], controller_);
    return std::move(page.root);
}

tk::Screen::BackReply SettingsScreen::back(tk::ActContext& context) {
    // From the rows, Back goes to the categories first.
    if (!view().focused.starts_with(std::string{tabsId} + "/")) {
        context.focus(tabId());
        context.sound(tk::Sound::Move);
        return BackReply::Stay;
    }
    return controller_.leave();
}

bool SettingsScreen::stepOut(int by) {
    const std::vector<ui::SettingsCategory>& categories = controller_.categories();
    if (!out_ || categories.empty() ||
        category_ != (by > 0 ? categories.back() : categories.front()).id) {
        return false;
    }
    // Leaving drops this screen.
    const SettingsController::StepOut out = out_;
    static_cast<void>(controller_.leave());
    out(by);
    return true;
}

bool SettingsScreen::act(tk::Action action, tk::ActContext& /*context*/) {
    if (action == tk::Action::PreviousTab || action == tk::Action::NextTab) {
        return stepOut(action == tk::Action::NextTab ? 1 : -1);
    }
    if (action == tk::Action::Options) {
        controller_.togglePin(category_, view().focused);
        return true;
    }
    if (action == tk::Action::Tertiary || action == tk::Action::Search) {
        controller_.search();
        return true;
    }
    if (action != tk::Action::Menu) {
        return false;
    }
    static_cast<void>(controller_.leave());
    return true;
}

std::vector<tk::Hint> SettingsScreen::hints() const {
    std::vector<tk::Hint> hints{
        tk::Hint{{tk::Action::Back}, "Back"},
        tk::Hint{{tk::Action::PreviousTab, tk::Action::NextTab}, "Category"},
        tk::Hint{{tk::Action::Tertiary}, "Search"}};
    if (std::string verb = controller_.pinVerb(category_, view().focused); !verb.empty()) {
        hints.push_back(tk::Hint{{tk::Action::Options}, std::move(verb)});
    }
    return hints;
}

std::optional<std::uint64_t> SettingsSubPage::revision() const {
    gpu2d::Fingerprint out;
    out.add(controller_.revision(id()));
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> SettingsSubPage::build(const tk::Theme& theme) {
    const ui::SettingsCategory& page = controller_.page(id());
    // A page can go while it shows: the Wi-Fi service stopped, the last paired device removed.
    if (!page.label.empty()) {
        title_ = page.label;
    }
    if (ui::narrow(theme, chrome_)) {
        ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
        frame.body->add<tk::Label>(title_, tk::TextRole::Title, true);
        addRows(*frame.body, theme, page, controller_);
        return std::move(frame.root);
    }
    ui::PageFrame<tk::Row> frame = ui::pageFrame<tk::Row>(theme, chrome_);
    tk::Column& side = frame.body->add<tk::Column>();
    side.fixWidth(theme.spacing.sidebarWidth);
    side.pad(tk::Insets{theme.spacing.gap, theme.spacing.pad, 0.0f, 0.0f});
    side.add<tk::Label>(title_, tk::TextRole::Title, true);
    addRows(*frame.body, theme, page, controller_);
    return std::move(frame.root);
}

bool SettingsSubPage::act(tk::Action action, tk::ActContext& /*context*/) {
    if (action == tk::Action::Options) {
        controller_.togglePin(id(), view().focused);
        return true;
    }
    if (action == tk::Action::Tertiary || action == tk::Action::Search) {
        controller_.search();
        return true;
    }
    if (action != tk::Action::Menu) {
        return false;
    }
    static_cast<void>(controller_.leave());
    return true;
}

std::vector<tk::Hint> SettingsSubPage::hints() const {
    std::vector<tk::Hint> hints = Screen::hints();
    hints.push_back(tk::Hint{{tk::Action::Tertiary}, "Search"});
    if (std::string verb = controller_.pinVerb(id(), view().focused); !verb.empty()) {
        hints.push_back(tk::Hint{{tk::Action::Options}, std::move(verb)});
    }
    return hints;
}

} // namespace opensu::app
