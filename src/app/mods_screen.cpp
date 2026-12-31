#include "mods_screen.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "lucent/text.h"
#include "mod_browse_screen.hpp"
#include "ui/image_view.hpp"
#include "ui/offer_card.hpp"
#include "ui/page_frame.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;

constexpr const char* tabsId = "mods/tabs";
constexpr std::array<const char*, 2> tabKeys{"installed", "browse"};
constexpr const char* addId = "mods/add";
constexpr const char* onId = "mods/on";
constexpr const char* placeId = "mods/place";
constexpr const char* removeId = "mods/remove";
constexpr const char* between = "  ·  ";
constexpr std::size_t columns = 3;
constexpr std::size_t narrowColumns = 2;

void join(std::string& out, const std::string& part) {
    if (!part.empty()) {
        out += out.empty() ? part : between + part;
    }
}

ui::OfferCardText cardOf(const ModsView::Row& row) {
    ui::OfferCardText text{row.mod.name, {}, {}, false};
    join(text.line, row.mod.version);
    join(text.line, row.mod.author);
    if (text.line.empty() && !row.mod.ours) {
        text.line = "Added by hand";
    }
    if (row.state) {
        const bool fails = row.state->on && !row.state->problem.empty();
        text.badge = fails ? "Does not load" : row.state->on ? "On" : "Off";
        text.strongBadge = row.state->on && !fails;
    }
    return text;
}

std::string statusText(const ModsView& view) {
    if (!view.busy.empty() || view.rows.empty()) {
        return view.busy;
    }
    std::string status = lucent::text::counted(view.rows.size(), "mod");
    if (view.tells) {
        join(status, std::to_string(std::ranges::count_if(view.rows,
                                                          [](const ModsView::Row& row) {
                                                              return row.state && row.state->on;
                                                          })) +
                         " on");
    }
    return status;
}

} // namespace

ModsScreen::ModsScreen(ModsController& controller, const ui::Chrome& chrome,
                       ui::ScreenImages& images)
    : Screen{"mods", "Mods"}, controller_{controller}, chrome_{chrome}, images_{images} {
}

std::optional<std::uint64_t> ModsScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(controller_.revision());
    chrome_.print(out);
    return out.value();
}

std::string ModsScreen::initialFocus() const {
    const ModsView& view = controller_.view();
    return view.rows.empty() ? addId : std::string{modItemPrefix} + view.rows.front().mod.id;
}

std::unique_ptr<tk::Widget> ModsScreen::build(const tk::Theme& theme) {
    if (controller_.browser().sites().empty()) {
        ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
        addInstalled(*frame.body, theme);
        return std::move(frame.root);
    }
    std::vector<tk::Tabs::Tab> tabs{tk::Tabs::Tab{tabKeys[0], "Installed"},
                                    tk::Tabs::Tab{tabKeys[1], "Browse"}};
    ui::TabbedPage page = ui::tabbedPage(theme, chrome_, tabsId, std::move(tabs),
                                         controller_.browsing() ? 1 : 0, [this](std::size_t tab) {
                                             controller_.browse(tab == 1);
                                         });
    tk::Column& body = page.body->add<tk::Column>();
    body.grow();
    if (controller_.browsing()) {
        addSiteMods(body, theme, chrome_, images_, controller_);
    } else {
        addInstalled(body, theme);
    }
    return std::move(page.root);
}

void ModsScreen::addInstalled(tk::Column& body, const tk::Theme& theme) {
    const ModsView& view = controller_.view();
    body.space(theme.spacing.pad * 0.75f);
    tk::Row& heading = body.add<tk::Row>();
    heading.align(tk::Align::Centre).space(theme.spacing.pad);
    heading.add<tk::Label>(view.game, tk::TextRole::Title).grow();
    heading.add<tk::Label>(statusText(view), tk::TextRole::Caption).colour(theme.colours.inkMuted);
    heading.add<tk::Button>(addId, "Add from a file", [this] {
        controller_.chooseFile();
    });
    if (view.rows.empty()) {
        body.add<tk::Label>("No mods here yet. Add one from a file: a mod's own file, or the .zip "
                            "it was downloaded as.",
                            tk::TextRole::Body, true)
            .colour(theme.colours.inkMuted);
        return;
    }
    tk::ScrollView& scroll = body.add<tk::ScrollView>("mods/scroll");
    scroll.grow();
    tk::Grid& grid = scroll.content<tk::Column>().add<tk::Grid>(
        "mods/items", ui::narrow(theme, chrome_) ? narrowColumns : columns);
    grid.space(theme.spacing.pad * 0.75f);
    grid.pad(tk::Insets::all(theme.shape.focusRing + theme.shape.focusGap));
    for (const ModsView::Row& row : view.rows) {
        grid.add<ui::OfferCard>(std::string{modItemPrefix} + row.mod.id, images_, row.mod.picture,
                                cardOf(row),
                                [this, id = row.mod.id] {
                                    controller_.openMod(id);
                                })
            .standIn(ui::Icon::Puzzle)
            .wholeIcons();
    }
}

const ModsView::Row* ModsScreen::focused() const {
    const std::string& at = view().focused;
    const ModsView::Row* row = at.starts_with(modItemPrefix)
                                   ? controller_.view().find(at.substr(modItemPrefix.size()))
                                   : nullptr;
    return row != nullptr && row->state ? row : nullptr;
}

tk::Screen::BackReply ModsScreen::back(tk::ActContext& context) {
    // From a tab's contents, Back goes to the tabs first.
    if (!controller_.browser().sites().empty() &&
        !view().focused.starts_with(std::string{tabsId} + "/")) {
        context.focus(std::string{tabsId} + "/" + tabKeys.at(controller_.browsing() ? 1 : 0));
        context.sound(tk::Sound::Move);
        return BackReply::Stay;
    }
    controller_.close();
    return BackReply::Stay;
}

bool ModsScreen::act(tk::Action action, tk::ActContext& context) {
    if (action == tk::Action::Secondary) {
        if (controller_.browsing()) {
            controller_.askSearch();
        } else {
            controller_.chooseFile();
        }
        return true;
    }
    if (const ModsView::Row* row = focused(); action == tk::Action::Tertiary && row != nullptr) {
        context.sound(tk::Sound::Activate);
        controller_.turn(row->mod.id);
        return true;
    }
    return false;
}

std::vector<tk::Hint> ModsScreen::hints() const {
    std::vector<tk::Hint> hints{tk::Hint{{tk::Action::Back}, "Back"}};
    if (controller_.browsing()) {
        hints.push_back(tk::Hint{{tk::Action::Secondary}, "Search"});
    } else if (view().focused != addId) {
        hints.push_back(tk::Hint{{tk::Action::Secondary}, "Add from a file"});
    }
    if (!controller_.browser().sites().empty()) {
        hints.push_back(tk::Hint{{tk::Action::PreviousTab, tk::Action::NextTab}, "Tab"});
    }
    if (const ModsView::Row* row = focused(); row != nullptr && row->state) {
        hints.push_back(tk::Hint{{tk::Action::Tertiary}, row->state->on ? "Turn off" : "Turn on"});
    }
    return hints;
}

ModScreen::ModScreen(ModsController& controller, const ui::Chrome& chrome, ui::ScreenImages& images,
                     std::string mod)
    : Screen{"mod", {}}, controller_{controller}, chrome_{chrome}, images_{images},
      mod_{std::move(mod)} {
}

std::optional<std::uint64_t> ModScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(controller_.revision());
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> ModScreen::build(const tk::Theme& theme) {
    const ModsView::Row* row = controller_.view().find(mod_);
    if (row == nullptr || row->mod.picture.empty() || ui::narrow(theme, chrome_)) {
        ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
        if (row == nullptr) {
            return std::move(frame.root);
        }
        tk::ScrollView& scroll = frame.body->add<tk::ScrollView>("mods/text");
        scroll.grow();
        tk::Column& all = scroll.content<tk::Column>();
        if (!row->mod.picture.empty()) {
            all.add<ui::ImageView>(images_, row->mod.picture, ui::OfferCard::artAspect);
        }
        addFacts(all, theme, *row);
        return std::move(frame.root);
    }
    ui::PageFrame<tk::Row> frame = ui::pageFrame<tk::Row>(theme, chrome_);
    frame.body->space(theme.spacing.pad * 2.0f);
    tk::Column& picture = frame.body->add<tk::Column>();
    picture.grow();
    picture.add<ui::ImageView>(images_, row->mod.picture, ui::OfferCard::artAspect);
    tk::ScrollView& scroll = frame.body->add<tk::ScrollView>("mods/text");
    scroll.grow(1.2f);
    addFacts(scroll.content<tk::Column>(), theme, *row);
    return std::move(frame.root);
}

void ModScreen::addFacts(tk::Column& column, const tk::Theme& theme, const ModsView::Row& row) {
    const ModsView& view = controller_.view();
    const port::Mod& mod = row.mod;
    column.space(theme.spacing.gap * 1.5f);
    column.pad(tk::Insets::all(theme.shape.focusRing + theme.shape.focusGap));
    column.add<tk::Label>(mod.name, tk::TextRole::Title, true);
    std::string facts = mod.version.empty() ? std::string{} : "Version " + mod.version;
    join(facts, mod.author);
    join(facts, mod.game.empty() ? std::string{} : "Made for " + view.game + " " + mod.game);
    join(facts, view.busy);
    if (!facts.empty()) {
        column.add<tk::Label>(facts, tk::TextRole::Body, true).colour(theme.colours.inkMuted);
    }
    if (row.state) {
        column.add<tk::Toggle>(onId, tk::Item::Text{"On", row.state->problem}, row.state->on,
                               [this](bool) {
                                   controller_.turn(mod_);
                               });
    }
    if (view.ordered && view.rows.size() > 1) {
        std::vector<std::string> places;
        for (std::size_t at = 1; at <= view.rows.size(); ++at) {
            places.push_back(std::to_string(at) + " of " + std::to_string(view.rows.size()));
        }
        column.add<tk::Choice>(placeId, tk::Item::Text{"Loads", {}}, std::move(places),
                               static_cast<std::size_t>(&row - view.rows.data()),
                               [this](std::size_t place) {
                                   controller_.move(mod_, place);
                               });
    }
    if (mod.ours) {
        column.add<tk::Item>(removeId, tk::Item::Text{"Remove", {}})
            .confirmFirst("Remove " + mod.name + "?", "Its files are deleted.", "Remove")
            .onPress(
                [this] {
                    controller_.remove(mod_);
                },
                "Remove");
    } else {
        column
            .add<tk::Label>("Added by hand, so it is removed by hand as well.",
                            tk::TextRole::Caption, true)
            .colour(theme.colours.inkMuted);
    }
    if (!mod.description.empty()) {
        column.add<tk::Label>(mod.description, tk::TextRole::Body, true);
    }
}

} // namespace opensu::app
