#include "details_screen.hpp"

#include <filesystem>
#include <memory>
#include <utility>
#include <vector>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "ui/icon_widgets.hpp"
#include "ui/image_view.hpp"
#include "ui/page_frame.hpp"
#include "ui/row_widgets.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;

/// A box cover's width over its height.
constexpr float coverAspect = 2.0f / 3.0f;
/// The cover's share of the room beside the action pane, against the facts' 1.
constexpr float coverShare = 0.6f;
/// The action pane's width, in dp.
constexpr float actionsDp = 360.0f;
/// A logo's height on a page headed by the wide picture, in dp, and its shape while it loads.
constexpr float logoDp = 112.0f;
constexpr float logoAspect = 2.6f;
/// The narrowest the cover and facts take beside the action pane, in dp; under it (a portrait
/// screen) they stand above. A handheld's 853 dp across keeps them beside it.
constexpr float besideDp = actionsDp + 340.0f;
/// The More card's widest, in dp.
constexpr float moreDp = 760.0f;

void addFact(tk::Column& facts, const tk::Theme& theme, const ui::SettingsRow& fact) {
    tk::Column& pair = facts.add<tk::Column>();
    pair.space(theme.spacing.gap * 0.5f);
    pair.add<tk::Label>(fact.label, tk::TextRole::Caption).colour(theme.colours.inkMuted);
    pair.add<tk::Label>(fact.value, tk::TextRole::Body, true);
}

} // namespace

std::string DetailsScreen::title() const {
    const ui::GameDetails* details = controller_.details();
    return details == nullptr ? std::string{} : details->title;
}

std::optional<std::uint64_t> DetailsScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(controller_.details() != nullptr);
    out.add(controller_.revision());
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> DetailsScreen::build(const tk::Theme& theme) {
    const ui::GameDetails* details = controller_.details();
    const bool headed = controller_.headed();
    std::unique_ptr<tk::Backdrop> root;
    if (headed) {
        root = std::make_unique<ui::WideBackdrop>(images_, details->wide);
    } else {
        root = std::make_unique<ui::PictureBackdrop>(
            images_, details == nullptr ? std::filesystem::path{} : details->hero);
    }
    ui::PageFrame<tk::Row> frame = ui::pageFrame<tk::Row>(theme, chrome_, std::move(root));
    if (details == nullptr) {
        close();
        return std::move(frame.root);
    }
    frame.body->stackBelow(besideDp);
    if (headed) {
        addHeaded(theme, *frame.body, *details);
    } else {
        addCovered(theme, *frame.body, *details);
    }

    tk::List& list = frame.body->add<tk::List>("details/actions", theme.spacing.gap * 2.0f);
    list.fixWidth(actionsDp);
    list.grow(3.0f);
    auto launch = [this, row = ui::copyRowId(details->launch.gameId, details->launch.rowId)] {
        controller_.run(row, 0);
    };
    list.rows().add<ui::IconButton>(std::string{ui::detailsLaunchId}, details->launch.label,
                                    std::move(launch), tk::ButtonKind::Primary, images_,
                                    ui::playMarks(details->launch.runner, details->launch.streams));
    for (const ui::SettingsRow& row : details->actions) {
        ui::addRow(list.rows(), row, controller_, images_);
    }
    return std::move(frame.root);
}

void DetailsScreen::addFacts(const tk::Theme& theme, tk::Column& about,
                             const ui::GameDetails& details) const {
    about.add<tk::Label>(details.badge, tk::TextRole::Caption).colour(theme.colours.inkMuted);
    tk::ScrollView& scroll = about.add<tk::ScrollView>("details/facts");
    scroll.grow();
    tk::Column& facts = scroll.content<tk::Column>();
    facts.pad(tk::Insets{0.0f, theme.spacing.pad, 0.0f, 0.0f}).space(theme.spacing.pad * 0.75f);
    for (const ui::SettingsRow& fact : details.facts) {
        addFact(facts, theme, fact);
    }
}

void DetailsScreen::addCovered(const tk::Theme& theme, tk::Row& body,
                               const ui::GameDetails& details) {
    tk::Row& top = body.add<tk::Row>();
    top.align(tk::Align::Stretch).space(theme.spacing.pad);
    // Stacked, the cover and facts take two parts of the height and the actions three.
    top.grow(2.0f);
    tk::Column& art = top.add<tk::Column>();
    art.grow(coverShare);
    art.add<ui::ImageView>(images_, details.art, coverAspect)
        .whole(tk::Align::Start)
        .loading([this] {
            return controller_.artDownloading();
        })
        .grow();

    tk::Column& about = top.add<tk::Column>();
    about.grow();
    about.space(theme.spacing.gap);
    about.add<tk::Label>(details.title, tk::TextRole::Title, true);
    addFacts(theme, about, details);
}

void DetailsScreen::addHeaded(const tk::Theme& theme, tk::Row& body,
                              const ui::GameDetails& details) {
    tk::Column& about = body.add<tk::Column>();
    // Stacked, the picture shows above the actions, which take most of the height.
    about.grow(2.0f);
    about.space(theme.spacing.gap);
    about.add<tk::Spacer>(1.0f);
    if (details.logo.empty()) {
        about.add<tk::Label>(details.title, tk::TextRole::Title, true);
    } else {
        about.add<ui::ImageView>(images_, details.logo, logoAspect)
            .whole(tk::Align::Start)
            .bare()
            .fixHeight(logoDp);
    }
    tk::Column& below = about.add<tk::Column>();
    below.grow(1.2f);
    below.pad(tk::Insets{0.0f, theme.spacing.pad, 0.0f, 0.0f}).space(theme.spacing.gap);
    addFacts(theme, below, details);
}

tk::Screen::BackReply DetailsScreen::back(tk::ActContext& /*context*/) {
    controller_.close();
    return BackReply::Stay;
}

std::vector<tk::Hint> DetailsScreen::hints() const {
    return {tk::Hint{{tk::Action::Back}, "Back"}};
}

std::string DetailsScreen::initialFocus() const {
    return std::string{ui::detailsLaunchId};
}

std::optional<std::uint64_t> DetailsListScreen::revision() const {
    const bool open = controller_.details() != nullptr;
    gpu2d::Fingerprint out;
    out.add(seen_(open ? rows_() : std::vector<ui::SettingsRow>{}));
    out.add(open);
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> DetailsListScreen::build(const tk::Theme& theme) {
    ui::CardFrame frame = ui::tallCard(theme, chrome_, moreDp);
    const ui::GameDetails* details = controller_.details();
    const std::vector<ui::SettingsRow> rows =
        details == nullptr ? std::vector<ui::SettingsRow>{} : rows_();
    if (details == nullptr || rows.empty()) {
        close();
        return std::move(frame.root);
    }
    tk::Card& card = *frame.card;
    card.add<tk::Label>(title(), tk::TextRole::Title);
    card.add<tk::Label>(details->title, tk::TextRole::Caption).colour(theme.colours.inkMuted);
    tk::List& list = card.add<tk::List>(id() + "/list", theme.spacing.gap);
    list.grow();
    for (const ui::SettingsRow& row : rows) {
        ui::addRow(list.rows(), row, controller_, images_);
    }
    card.add<tk::HintBar>();
    return std::move(frame.root);
}

void DetailsListScreen::paintBackdrop(tk::Painter& painter, const gpu2d::Rect& viewport) const {
    painter.canvas.fillRect(viewport, painter.fade(painter.theme.colours.scrim));
}

std::vector<tk::Hint> DetailsListScreen::hints() const {
    return {tk::Hint{{tk::Action::Back}, "Back"}};
}

} // namespace opensu::app
