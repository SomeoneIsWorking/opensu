#include "mod_browse_screen.hpp"

#include <cstddef>
#include <utility>
#include <vector>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "lucent/text.h"
#include "ui/image_view.hpp"
#include "ui/offer_card.hpp"
#include "ui/size_text.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;

constexpr const char* installId = "mods/install";
constexpr const char* between = "  ·  ";
constexpr std::size_t columns = 3;
constexpr std::size_t narrowColumns = 2;

void join(std::string& out, const std::string& part) {
    if (!part.empty()) {
        out += out.empty() ? part : between + part;
    }
}

/// "4.1M downloads".
std::string countText(const port::ModSite& site, std::uint64_t count) {
    return ui::shortCount(count) + " " + std::string{site.counts()} + (count == 1 ? "" : "s");
}

std::string statusText(const ModBrowser& browser) {
    const ModBrowserView& view = browser.view();
    if (view.loading) {
        return "Asking " + std::string{browser.site().site->name()};
    }
    if (!view.answered || !view.error.empty() || view.list.mods.empty()) {
        return {};
    }
    std::string status = lucent::text::counted(view.list.total, "mod");
    if (browser.pageCount() > 1) {
        join(status, "Page " + std::to_string(view.search.page) + " of " +
                         std::to_string(browser.pageCount()));
    }
    return status;
}

void addControls(tk::Column& body, const tk::Theme& theme, ModsController& controller) {
    ModBrowser& browser = controller.browser();
    const ModBrowserView& view = browser.view();
    tk::Row& controls = body.add<tk::Row>();
    controls.align(tk::Align::Centre).space(theme.spacing.gap);
    if (browser.sites().size() > 1) {
        std::vector<std::string> names;
        for (const ModBrowser::Site& site : browser.sites()) {
            names.emplace_back(site.site->name());
        }
        controls
            .add<tk::Choice>("mods/from", tk::Item::Text{"From", {}}, std::move(names), view.site,
                             [&browser](std::size_t site) {
                                 browser.choose(site);
                             })
            .grow();
    }
    std::vector<std::string> orders = browser.site().site->orders(view.search);
    if (orders.size() > 1) {
        controls
            .add<tk::Choice>("mods/order", tk::Item::Text{"Order", {}}, std::move(orders),
                             view.search.order,
                             [&browser](std::size_t order) {
                                 browser.sort(order);
                             })
            .grow();
    }
    controls.add<tk::Item>("mods/find", tk::Item::Text{"Search", {}})
        .value(view.search.text)
        .onPress(
            [&controller] {
                controller.askSearch();
            },
            "Search", true)
        .grow();
}

void addPages(tk::Column& content, const tk::Theme& theme, ModsController& controller) {
    const std::uint32_t now = controller.browser().view().search.page;
    const std::uint32_t last = controller.browser().pageCount();
    if (last == 1) {
        return;
    }
    tk::Row& pages = content.add<tk::Row>();
    pages.align(tk::Align::Centre).space(theme.spacing.gap);
    pages.pad(tk::Insets::all(theme.shape.focusRing + theme.shape.focusGap));
    if (now > 1) {
        pages.add<tk::Button>("mods/previous", "Previous page", [&controller, now] {
            controller.turnTo(now - 1);
        });
    }
    pages.add<tk::Spacer>();
    if (now < last) {
        pages.add<tk::Button>("mods/next", "Next page", [&controller, now] {
            controller.turnTo(now + 1);
        });
    }
}

} // namespace

void addSiteMods(tk::Column& body, const tk::Theme& theme, const ui::Chrome& chrome,
                 ui::ScreenImages& images, ModsController& controller) {
    ModBrowser& browser = controller.browser();
    const ModBrowserView& view = browser.view();
    const port::ModSite& site = *browser.site().site;
    body.space(theme.spacing.pad * 0.75f);
    tk::Row& heading = body.add<tk::Row>();
    heading.align(tk::Align::Centre);
    heading.add<tk::Label>(controller.view().game, tk::TextRole::Title).grow();
    heading.add<tk::Label>(statusText(browser), tk::TextRole::Caption)
        .colour(theme.colours.inkMuted);
    addControls(body, theme, controller);
    if (!view.error.empty()) {
        body.add<tk::Label>(view.error, tk::TextRole::Body, true).colour(theme.colours.danger);
        tk::Row& again = body.add<tk::Row>();
        again.add<tk::Button>("mods/retry", "Try again", [&browser] {
            browser.retry();
        });
        again.add<tk::Spacer>();
        return;
    }
    if (view.list.mods.empty()) {
        if (view.answered && !view.loading) {
            body.add<tk::Label>(view.search.text.empty()
                                    ? std::string{site.name()} + " has no mods for it yet."
                                    : "Nothing found for \"" + view.search.text + "\"",
                                tk::TextRole::Body, true)
                .colour(theme.colours.inkMuted);
        }
        return;
    }
    tk::ScrollView& scroll = body.add<tk::ScrollView>("mods/site-scroll");
    scroll.grow();
    tk::Column& content = scroll.content<tk::Column>();
    content.space(theme.spacing.pad);
    tk::Grid& grid = content.add<tk::Grid>("mods/site-items",
                                           ui::narrow(theme, chrome) ? narrowColumns : columns);
    grid.space(theme.spacing.pad * 0.75f);
    grid.pad(tk::Insets::all(theme.shape.focusRing + theme.shape.focusGap));
    for (const port::SiteMod& mod : view.list.mods) {
        ui::OfferCardText text{mod.name, mod.author, {}, false};
        join(text.line, countText(site, mod.count));
        if (controller.installedFile(mod.id) != nullptr) {
            text.badge = "Installed";
            text.strongBadge = true;
        }
        ui::OfferCard& card = grid.add<ui::OfferCard>(std::string{siteModPrefix} + mod.id, images,
                                                      controller.picture(mod.picture),
                                                      std::move(text), [&controller, id = mod.id] {
                                                          controller.openSiteMod(id);
                                                      });
        card.wholeIcons();
        if (!controller.pictureLoading(mod.picture)) {
            card.standIn(ui::Icon::Puzzle);
        }
    }
    addPages(content, theme, controller);
}

SiteModScreen::SiteModScreen(ModsController& controller, const ui::Chrome& chrome,
                             ui::ScreenImages& images, std::string mod)
    : Screen{"site-mod", {}}, controller_{controller}, chrome_{chrome}, images_{images},
      mod_{std::move(mod)} {
}

std::string SiteModScreen::initialFocus() const {
    return installId;
}

std::optional<std::uint64_t> SiteModScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(controller_.revision());
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> SiteModScreen::build(const tk::Theme& theme) {
    const auto& pages = controller_.browser().view().pages;
    const auto found = pages.find(mod_);
    const bool narrow = ui::narrow(theme, chrome_);
    if (found == pages.end() || narrow) {
        ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
        if (found != pages.end()) {
            tk::ScrollView& scroll = frame.body->add<tk::ScrollView>("mods/text");
            scroll.grow();
            addFacts(scroll.content<tk::Column>(), theme, found->second);
        }
        return std::move(frame.root);
    }
    ui::PageFrame<tk::Row> frame = ui::pageFrame<tk::Row>(theme, chrome_);
    frame.body->space(theme.spacing.pad * 2.0f);
    tk::Column& picture = frame.body->add<tk::Column>();
    picture.grow();
    const std::string& url = found->second.mod.picture;
    picture.add<ui::ImageView>(images_, controller_.picture(url), ui::OfferCard::artAspect)
        .whole(tk::Align::Centre)
        .loading([this, url] {
            return controller_.pictureLoading(url);
        })
        .standIn(ui::Icon::Puzzle);
    tk::ScrollView& scroll = frame.body->add<tk::ScrollView>("mods/text");
    scroll.grow(1.2f);
    addFacts(scroll.content<tk::Column>(), theme, found->second);
    return std::move(frame.root);
}

void SiteModScreen::addFacts(tk::Column& column, const tk::Theme& theme,
                             const ModBrowserView::Page& page) {
    const port::SiteMod& mod = page.mod;
    const port::ModSite& site = *controller_.browser().site().site;
    column.space(theme.spacing.gap * 1.5f);
    column.pad(tk::Insets::all(theme.shape.focusRing + theme.shape.focusGap));
    column.add<tk::Label>(mod.name, tk::TextRole::Title, true);
    std::string facts = mod.author;
    join(facts, mod.version.empty() ? std::string{} : "Version " + mod.version);
    if (page.whole || mod.count > 0) {
        join(facts, countText(site, mod.count));
    }
    join(facts, std::string{site.name()});
    column.add<tk::Label>(facts, tk::TextRole::Body, true).colour(theme.colours.inkMuted);
    if (!page.error.empty()) {
        column.add<tk::Label>(page.error, tk::TextRole::Body, true).colour(theme.colours.danger);
    }
    if (page.whole) {
        addFiles(column, theme, mod);
        addNeeds(column, mod);
    } else if (page.error.empty()) {
        column.add<tk::Label>("Asking " + std::string{site.name()}, tk::TextRole::Body)
            .colour(theme.colours.inkMuted);
    }
    if (!mod.description.empty()) {
        column.add<tk::Label>(mod.description, tk::TextRole::Body, true);
    }
}

void SiteModScreen::addFiles(tk::Column& column, const tk::Theme& theme, const port::SiteMod& mod) {
    if (mod.files.empty()) {
        column.add<tk::Label>("It has no file that can be installed.", tk::TextRole::Body, true)
            .colour(theme.colours.inkMuted);
        return;
    }
    const std::string* const here = controller_.installedFile(mod_);
    if (!controller_.fetching().empty() || mod.files.size() == 1) {
        tk::Row& row = column.add<tk::Row>();
        row.align(tk::Align::Centre).space(theme.spacing.pad);
        std::string beside = controller_.view().busy;
        if (!controller_.fetching().empty()) {
            row.add<tk::Button>(installId, "Cancel", [this] {
                controller_.cancelFetch();
            });
        } else {
            const port::SiteFile& file = mod.files.front();
            const bool same = here != nullptr && *here == file.id;
            const char* label = here == nullptr ? "Install" : same ? "Install again" : "Update";
            row.add<tk::Button>(
                installId, label,
                [this, file] {
                    controller_.fetch(mod_, file);
                },
                same ? tk::ButtonKind::Normal : tk::ButtonKind::Primary);
            if (beside.empty()) {
                beside = same ? "Installed" : std::string{};
                join(beside, ui::sizeText(file.size));
            }
        }
        row.add<tk::Label>(beside, tk::TextRole::Caption).colour(theme.colours.inkMuted).grow();
        return;
    }
    column.add<tk::SectionHeading>("Files");
    for (std::size_t at = 0; at < mod.files.size(); ++at) {
        const port::SiteFile& file = mod.files[at];
        std::string note = file.version.empty() ? std::string{} : "Version " + file.version;
        join(note, ui::sizeText(file.size));
        column
            .add<tk::Item>(at == 0 ? std::string{installId} : "mods/install/" + file.id,
                           tk::Item::Text{file.about.empty() ? file.name : file.about, note})
            .value(here != nullptr && *here == file.id ? "Installed" : "")
            .onPress(
                [this, file] {
                    controller_.fetch(mod_, file);
                },
                "Install");
    }
}

void SiteModScreen::addNeeds(tk::Column& column, const port::SiteMod& mod) {
    if (mod.needs.empty()) {
        return;
    }
    column.add<tk::SectionHeading>("Needs these too");
    for (const port::SiteMod& needed : mod.needs) {
        column.add<tk::Item>("mods/needs/" + needed.id, tk::Item::Text{needed.name, needed.author})
            .value(controller_.installedFile(needed.id) != nullptr ? "Installed" : "")
            .onPress(
                [this, id = needed.id] {
                    controller_.openSiteMod(id);
                },
                "Details", true);
    }
}

} // namespace opensu::app
