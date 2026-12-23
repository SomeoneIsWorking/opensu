#include "workshop_screen.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <utility>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "lucent/text.h"
#include "ui/image_view.hpp"
#include "ui/moment_text.hpp"
#include "ui/offer_card.hpp"
#include "ui/page_frame.hpp"
#include "ui/size_text.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;
namespace workshop = library::fumarole::workshop;
using workshop::Item;
using workshop::ItemState;

constexpr const char* tabsId = "workshop/tabs";
constexpr std::array<const char*, 2> tabKeys{"subscribed", "browse"};
constexpr const char* changeId = "workshop/change";
constexpr std::size_t columns = 3;
constexpr std::size_t narrowColumns = 2;
/// The most pictures an item's page shows under its main one.
constexpr std::size_t morePictures = 4;
constexpr const char* between = "  ·  ";

/// "12.3K", "4.5M".
std::string shortCount(std::uint64_t count) {
    const auto scaled = [count](std::uint64_t unit, const char* suffix) {
        const std::uint64_t tenths = count * 10 / unit;
        std::string text = std::to_string(tenths / 10);
        if (tenths < 100 && tenths % 10 != 0) {
            text += "." + std::to_string(tenths % 10);
        }
        return text + suffix;
    };
    if (count >= 1000000) {
        return scaled(1000000, "M");
    }
    return count >= 1000 ? scaled(1000, "K") : std::to_string(count);
}

void join(std::string& out, const std::string& part) {
    if (!part.empty()) {
        out += out.empty() ? part : between + part;
    }
}

/// "93% liked it"; empty with no votes.
std::string votesText(const Item& item) {
    const std::uint64_t votes = item.votesUp + item.votesDown;
    return votes == 0 ? std::string{} : std::to_string(item.votesUp * 100 / votes) + "% liked it";
}

std::string subscribersText(const Item& item) {
    return item.subscribers == 1 ? std::string{"1 subscriber"}
                                 : shortCount(item.subscribers) + " subscribers";
}

/// The day of `seconds` since the epoch; empty for none.
std::string dayText(std::int64_t seconds) {
    return seconds == 0 ? std::string{}
                        : ui::momentText(
                              std::chrono::system_clock::time_point{std::chrono::seconds{seconds}})
                              .substr(0, 10);
}

std::string titleOf(const Item& item) {
    if (!item.title.empty()) {
        return item.title;
    }
    return item.result == 1 ? "Item " + item.id : "No longer on Steam";
}

bool downloading(const WorkshopService::Job& job, const Item& item) {
    return job.active() && job.progress && job.progress->item == item.id;
}

/// How a subscribed item stands on this device.
std::string stateText(const WorkshopService::Job& job, const Item& item) {
    if (downloading(job, item)) {
        return "Downloading";
    }
    if (item.collection) {
        return "Collection";
    }
    switch (item.state) {
    case ItemState::Installed:
        return "Ready";
    case ItemState::Outdated:
        return job.active() ? "Waiting" : "Update waiting";
    case ItemState::Missing:
        return job.active() ? "Waiting" : "Not downloaded";
    case ItemState::Nothing:
        break;
    }
    return {};
}

std::string percentText(const library::fumarole::workshop::Progress& progress) {
    return progress.total == 0 ? std::string{}
                               : std::to_string(progress.done * 100 / progress.total) + "%";
}

/// "Downloading Neighbor's Home · 42%"; empty while nothing downloads.
std::string jobText(const WorkshopService::Job& job) {
    if (!job.active()) {
        return {};
    }
    if (!job.progress || job.progress->total == 0) {
        return "Checking the items here";
    }
    return "Downloading " + job.progress->title + between + percentText(*job.progress);
}

ui::OfferCardText cardOf(const WorkshopView& view, const Item& item) {
    ui::OfferCardText text{titleOf(item), {}, {}, false};
    if (view.tab == WorkshopTab::Subscribed) {
        join(text.line, item.size == 0 ? std::string{} : ui::sizeText(item.size));
        text.badge = stateText(view.job, item);
        text.strongBadge = downloading(view.job, item);
        return text;
    }
    text.line = subscribersText(item);
    if (item.subscribed) {
        text.badge = "Subscribed";
        text.strongBadge = true;
    } else if (item.collection) {
        text.badge = "Collection";
    }
    return text;
}

std::string statusText(const WorkshopView& view) {
    const bool browse = view.tab == WorkshopTab::Browse;
    const WorkshopListing& listing = browse ? view.browse : view.subscribed;
    if (listing.loading && (browse || listing.items.empty())) {
        return "Asking Steam";
    }
    if (!listing.error.empty()) {
        return {};
    }
    if (const std::string job = jobText(view.job); !job.empty()) {
        return job;
    }
    if (!listing.answered) {
        return listing.loading ? "Asking Steam" : std::string{};
    }
    if (listing.items.empty()) {
        return {};
    }
    std::string status = lucent::text::counted(listing.total, "item");
    if (browse && view.pageCount() > 1) {
        join(status, "Page " + std::to_string(view.search.page) + " of " +
                         std::to_string(view.pageCount()));
    }
    return status;
}

/// What an empty list says.
std::string emptyText(const WorkshopView& view) {
    if (view.tab == WorkshopTab::Subscribed) {
        return "Nothing here yet. Subscribe to items in Browse, and they are downloaded for " +
               view.game + ".";
    }
    if (!view.search.text.empty()) {
        return "Nothing found for \"" + view.search.text + "\"";
    }
    return view.search.tag.empty() ? "The Workshop has no items yet"
                                   : "No items with the tag " + view.search.tag;
}

} // namespace

WorkshopScreen::WorkshopScreen(WorkshopController& controller, const ui::Chrome& chrome,
                               ui::ScreenImages& images)
    : Screen{"workshop", "Workshop"}, controller_{controller}, chrome_{chrome}, images_{images} {
}

std::optional<std::uint64_t> WorkshopScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(controller_.revision());
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> WorkshopScreen::build(const tk::Theme& theme) {
    const WorkshopView& view = controller_.view();
    const bool browse = view.tab == WorkshopTab::Browse;
    std::vector<tk::Tabs::Tab> tabs{tk::Tabs::Tab{tabKeys[0], "Subscribed"},
                                    tk::Tabs::Tab{tabKeys[1], "Browse"}};
    ui::TabbedPage page = ui::tabbedPage(
        theme, chrome_, tabsId, std::move(tabs), browse ? 1 : 0, [this](std::size_t index) {
            controller_.choose(index == 1 ? WorkshopTab::Browse : WorkshopTab::Subscribed);
        });
    tk::Column& body = page.body->add<tk::Column>();
    body.space(theme.spacing.pad * 0.75f);
    body.grow();
    tk::Row& heading = body.add<tk::Row>();
    heading.align(tk::Align::Centre);
    heading.add<tk::Label>(view.game, tk::TextRole::Title).grow();
    heading.add<tk::Label>(statusText(view), tk::TextRole::Caption).colour(theme.colours.inkMuted);
    if (browse) {
        addBrowseControls(body, theme);
    }
    addItems(body, theme, browse ? view.browse : view.subscribed);
    return std::move(page.root);
}

void WorkshopScreen::addBrowseControls(tk::Container& body, const tk::Theme& theme) {
    const WorkshopView& view = controller_.view();
    tk::Row& controls = body.add<tk::Row>();
    controls.align(tk::Align::Centre).space(theme.spacing.gap);
    std::vector<std::string> orders;
    std::size_t order = 0;
    for (const workshop::SortName& name : workshop::sortNames) {
        if (name.sort == workshop::Sort::Match && view.search.text.empty()) {
            continue;
        }
        if (name.sort == view.search.sort) {
            order = orders.size();
        }
        orders.emplace_back(name.label);
    }
    controls
        .add<tk::Choice>("workshop/sort", tk::Item::Text{"Order", {}}, std::move(orders), order,
                         [this](std::size_t index) {
                             controller_.sort(workshop::sortNames.at(index).sort);
                         })
        .grow(1.6f);
    if (!view.tags.empty()) {
        std::vector<std::string> tags{"All"};
        tags.insert(tags.end(), view.tags.begin(), view.tags.end());
        const auto chosen = std::ranges::find(view.tags, view.search.tag);
        controls
            .add<tk::Choice>("workshop/tag", tk::Item::Text{"Tag", {}}, std::move(tags),
                             chosen == view.tags.end()
                                 ? 0
                                 : static_cast<std::size_t>(chosen - view.tags.begin()) + 1,
                             [this](std::size_t index) {
                                 controller_.tag(index == 0
                                                     ? std::string{}
                                                     : controller_.view().tags.at(index - 1));
                             })
            .grow();
    }
    controls.add<tk::Item>("workshop/find", tk::Item::Text{"Search", {}})
        .value(view.search.text)
        .onPress(
            [this] {
                controller_.askSearch();
            },
            "Search", true)
        .grow();
}

void WorkshopScreen::addItems(tk::Container& body, const tk::Theme& theme,
                              const WorkshopListing& listing) {
    const WorkshopView& view = controller_.view();
    if (!listing.error.empty()) {
        body.add<tk::Label>(listing.error, tk::TextRole::Body, true).colour(theme.colours.danger);
        tk::Row& again = body.add<tk::Row>();
        again.add<tk::Button>("workshop/retry", "Try again", [this] {
            controller_.retry();
        });
        again.add<tk::Spacer>();
    }
    if (listing.items.empty()) {
        if (listing.answered && !listing.loading && listing.error.empty()) {
            body.add<tk::Label>(emptyText(view), tk::TextRole::Body, true)
                .colour(theme.colours.inkMuted);
        }
        return;
    }
    tk::ScrollView& scroll = body.add<tk::ScrollView>("workshop/scroll");
    scroll.grow();
    tk::Column& content = scroll.content<tk::Column>();
    content.space(theme.spacing.pad);
    tk::Grid& grid = content.add<tk::Grid>("workshop/items",
                                           ui::narrow(theme, chrome_) ? narrowColumns : columns);
    grid.space(theme.spacing.pad * 0.75f);
    grid.pad(tk::Insets::all(theme.shape.focusRing + theme.shape.focusGap));
    for (const Item& item : listing.items) {
        grid.add<ui::OfferCard>(std::string{workshopItemPrefix} + item.id, images_,
                                controller_.picture(item.previewUrl), cardOf(view, item),
                                [this, id = item.id] {
                                    controller_.openItem(id);
                                });
    }
    if (view.tab != WorkshopTab::Browse || view.pageCount() == 1) {
        return;
    }
    tk::Row& pages = content.add<tk::Row>();
    pages.align(tk::Align::Centre).space(theme.spacing.gap);
    pages.pad(tk::Insets::all(theme.shape.focusRing + theme.shape.focusGap));
    const std::uint32_t now = view.search.page;
    if (now > 1) {
        pages.add<tk::Button>("workshop/previous", "Previous page", [this, now] {
            controller_.page(now - 1);
        });
    }
    pages.add<tk::Spacer>();
    if (now < view.pageCount()) {
        pages.add<tk::Button>("workshop/next", "Next page", [this, now] {
            controller_.page(now + 1);
        });
    }
}

tk::Screen::BackReply WorkshopScreen::back(tk::ActContext& context) {
    // From a tab's contents, Back goes to the tabs first.
    if (!view().focused.starts_with(std::string{tabsId} + "/")) {
        context.focus(std::string{tabsId} + "/" +
                      tabKeys.at(controller_.view().tab == WorkshopTab::Browse ? 1 : 0));
        context.sound(tk::Sound::Move);
        return BackReply::Stay;
    }
    controller_.close();
    return BackReply::Stay;
}

bool WorkshopScreen::act(tk::Action action, tk::ActContext& /*context*/) {
    if (action == tk::Action::Secondary) {
        controller_.askSearch();
        return true;
    }
    return false;
}

std::vector<tk::Hint> WorkshopScreen::hints() const {
    return {tk::Hint{{tk::Action::Back}, "Back"}, tk::Hint{{tk::Action::Secondary}, "Search"},
            tk::Hint{{tk::Action::PreviousTab, tk::Action::NextTab}, "Tab"}};
}

WorkshopItemScreen::WorkshopItemScreen(WorkshopController& controller, const ui::Chrome& chrome,
                                       ui::ScreenImages& images, std::string item)
    : Screen{"workshop-item", {}}, controller_{controller}, chrome_{chrome}, images_{images},
      item_{std::move(item)} {
}

std::string WorkshopItemScreen::initialFocus() const {
    return changeId;
}

std::optional<std::uint64_t> WorkshopItemScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(controller_.revision());
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> WorkshopItemScreen::build(const tk::Theme& theme) {
    const auto found = controller_.view().pages.find(item_);
    if (found == controller_.view().pages.end()) {
        ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
        return std::move(frame.root);
    }
    const WorkshopItemPage& page = found->second;
    if (ui::narrow(theme, chrome_)) {
        ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
        tk::ScrollView& scroll = frame.body->add<tk::ScrollView>("workshop/text");
        scroll.grow();
        tk::Column& all = scroll.content<tk::Column>();
        all.space(theme.spacing.pad);
        addPictures(all, theme, page.item);
        addFacts(all, theme, page);
        return std::move(frame.root);
    }
    ui::PageFrame<tk::Row> frame = ui::pageFrame<tk::Row>(theme, chrome_);
    frame.body->space(theme.spacing.pad * 2.0f);
    tk::Column& pictures = frame.body->add<tk::Column>();
    pictures.grow();
    addPictures(pictures, theme, page.item);
    tk::ScrollView& scroll = frame.body->add<tk::ScrollView>("workshop/text");
    scroll.grow(1.2f);
    addFacts(scroll.content<tk::Column>(), theme, page);
    return std::move(frame.root);
}

void WorkshopItemScreen::addPictures(tk::Column& column, const tk::Theme& theme, const Item& item) {
    column.space(theme.spacing.gap * 1.5f);
    const auto show = [this](tk::Container& to, const std::string& url) -> ui::ImageView& {
        return to.add<ui::ImageView>(images_, controller_.picture(url), ui::OfferCard::artAspect)
            .loading([this, url] {
                return controller_.pictureLoading(url);
            });
    };
    show(column, item.previewUrl);
    std::vector<std::string> more;
    for (const std::string& url : item.previews) {
        if (url != item.previewUrl && more.size() < morePictures) {
            more.push_back(url);
        }
    }
    if (more.empty()) {
        return;
    }
    tk::Grid& grid = column.add<tk::Grid>("workshop/pictures", 2);
    grid.space(theme.spacing.gap * 1.5f);
    for (const std::string& url : more) {
        show(grid, url);
    }
}

void WorkshopItemScreen::addFacts(tk::Column& column, const tk::Theme& theme,
                                  const WorkshopItemPage& page) {
    const Item& item = page.item;
    const WorkshopView& view = controller_.view();
    const float ring = theme.shape.focusRing + theme.shape.focusGap;
    column.space(theme.spacing.gap * 1.5f);
    column.pad(tk::Insets::all(ring));
    column.add<tk::Label>(titleOf(item), tk::TextRole::Title, true);
    const auto muted = [&column, &theme](const std::string& text, tk::TextRole role) {
        if (!text.empty()) {
            column.add<tk::Label>(text, role, true).colour(theme.colours.inkMuted);
        }
    };
    std::string counts = page.whole || item.subscribers > 0 ? subscribersText(item) : std::string{};
    join(counts, votesText(item));
    muted(counts, tk::TextRole::Body);
    std::string facts = item.size == 0 ? std::string{} : ui::sizeText(item.size);
    if (const std::string day = dayText(item.updated); !day.empty()) {
        join(facts, "Updated " + day);
    }
    muted(facts, tk::TextRole::Caption);
    std::string tags;
    for (const std::string& tag : item.tags) {
        tags += (tags.empty() ? "" : ", ") + tag;
    }
    muted(tags, tk::TextRole::Caption);
    tk::Row& buttons = column.add<tk::Row>();
    buttons.align(tk::Align::Centre).space(theme.spacing.pad);
    const char* label = item.subscribed ? "Unsubscribe" : "Subscribe";
    if (page.changing) {
        label = item.subscribed ? "Unsubscribing" : "Subscribing";
    }
    buttons.add<tk::Button>(
        changeId, label,
        [this] {
            const auto now = controller_.view().pages.find(item_);
            if (now != controller_.view().pages.end()) {
                controller_.setSubscribed(item_, !now->second.item.subscribed);
            }
        },
        item.subscribed ? tk::ButtonKind::Normal : tk::ButtonKind::Primary);
    std::string state = item.subscribed ? stateText(view.job, item) : std::string{};
    if (item.subscribed && view.job.progress && downloading(view.job, item)) {
        join(state, percentText(*view.job.progress));
    }
    buttons.add<tk::Label>(state, tk::TextRole::Caption).colour(theme.accentInk()).grow();
    if (!page.error.empty()) {
        column.add<tk::Label>(page.error, tk::TextRole::Body, true).colour(theme.colours.danger);
    }
    if (!page.related.empty()) {
        column.add<tk::SectionHeading>(item.collection ? "In this collection" : "Needs these too");
        for (const Item& other : page.related) {
            column
                .add<tk::Item>("workshop/related/" + other.id,
                               tk::Item::Text{titleOf(other), subscribersText(other)})
                .value(other.subscribed ? "Subscribed" : "")
                .onPress(
                    [this, id = other.id] {
                        controller_.openItem(id);
                    },
                    "Details", true);
        }
    }
    if (!item.description.empty()) {
        column.add<tk::Label>(item.description, tk::TextRole::Body, true);
    } else if (!page.whole && page.error.empty()) {
        muted("Asking Steam", tk::TextRole::Body);
    }
}

} // namespace opensu::app
