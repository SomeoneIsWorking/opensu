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
    ui::PageFrame<tk::Row> frame = ui::pageFrame<tk::Row>(
        theme, chrome_,
        std::make_unique<ui::PictureBackdrop>(images_, details == nullptr ? std::filesystem::path{}
                                                                          : details->hero));
    if (details == nullptr) {
        close();
        return std::move(frame.root);
    }
    frame.body->stackBelow(besideDp);
    tk::Row& top = frame.body->add<tk::Row>();
    top.align(tk::Align::Stretch).space(theme.spacing.pad);
    // Stacked, the cover and facts take two parts of the height and the actions three.
    top.grow(2.0f);
    tk::Column& art = top.add<tk::Column>();
    art.grow(coverShare);
    art.add<ui::ImageView>(images_, details->art, coverAspect)
        .whole(tk::Align::Start)
        .loading([this] {
            return controller_.artDownloading();
        })
        .grow();

    tk::Column& about = top.add<tk::Column>();
    about.grow();
    about.space(theme.spacing.gap);
    about.add<tk::Label>(details->title, tk::TextRole::Title, true);
    about.add<tk::Label>(details->badge, tk::TextRole::Caption).colour(theme.colours.inkMuted);
    tk::ScrollView& scroll = about.add<tk::ScrollView>("details/facts");
    scroll.grow();
    tk::Column& facts = scroll.content<tk::Column>();
    facts.pad(tk::Insets{0.0f, theme.spacing.pad, 0.0f, 0.0f}).space(theme.spacing.pad * 0.75f);
    for (const ui::SettingsRow& fact : details->facts) {
        addFact(facts, theme, fact);
    }

    tk::Card& pane = frame.body->add<tk::Card>();
    pane.fixWidth(actionsDp);
    pane.grow(3.0f);
    pane.pad(tk::Insets::all(theme.spacing.gap * 2.0f));
    tk::List& list = pane.add<tk::List>("details/actions", theme.spacing.gap);
    list.grow();
    auto launch = [this, game = details->launch.gameId] {
        controller_.launch(game);
    };
    list.rows().add<ui::IconButton>(std::string{ui::detailsLaunchId}, details->launch.label,
                                    std::move(launch), tk::ButtonKind::Primary, images_,
                                    ui::playMarks(details->launch.runner, details->launch.streams));
    for (const ui::SettingsRow& row : details->actions) {
        ui::addRow(list.rows(), row, controller_, images_);
    }
    return std::move(frame.root);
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
