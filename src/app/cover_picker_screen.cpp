#include "cover_picker_screen.hpp"

#include <cstddef>
#include <string>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "ui/image_view.hpp"
#include "ui/page_frame.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;

/// The card's widest, in dp, and the covers across it.
constexpr float cardDp = 1040.0f;
constexpr std::size_t columns = 5;

} // namespace

std::optional<std::uint64_t> CoverPickerScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(seen_(controller_.status(), controller_.picks()));
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> CoverPickerScreen::build(const tk::Theme& theme) {
    const tk::Spacing& spacing = theme.spacing;
    ui::CardFrame frame = ui::tallCard(theme, chrome_, cardDp);
    tk::Card& card = *frame.card;
    card.space(spacing.gap);
    card.add<tk::Label>(title(), tk::TextRole::Title);
    card.add<tk::Label>(controller_.status(), tk::TextRole::Caption).colour(theme.colours.inkMuted);
    if (controller_.searchesWeb()) {
        card.add<tk::Button>("covers/web", "Search the web", [this] {
            controller_.searchWeb({});
        });
    }
    tk::ScrollView& scroll = card.add<tk::ScrollView>("covers/scroll");
    scroll.grow();
    tk::Grid& grid = scroll.content<tk::Grid>("covers", columns);
    grid.space(spacing.pad * 0.75f);
    grid.pad(tk::Insets::all(theme.shape.focusRing + theme.shape.focusGap));
    const std::vector<CoverPickerController::Pick>& picks = controller_.picks();
    for (std::size_t i = 0; i < picks.size(); ++i) {
        tk::CardButton& cell = grid.add<tk::CardButton>(
            "cover/" + std::to_string(i),
            [this, i] {
                controller_.choose(i);
            },
            "Choose");
        cell.mark(i == 0);
        cell.pad(tk::Insets::all(spacing.gap * 1.5f)).space(spacing.gap);
        cell.add<ui::ImageView>(images_, picks[i].file, 1.0f).whole(tk::Align::Centre);
        cell.add<tk::Label>(picks[i].label, tk::TextRole::Caption).colour(theme.colours.inkMuted);
    }
    card.add<tk::HintBar>();
    return std::move(frame.root);
}

void CoverPickerScreen::paintBackdrop(tk::Painter& painter, const gpu2d::Rect& viewport) const {
    painter.canvas.fillRect(viewport, painter.fade(painter.theme.colours.scrim));
}

tk::Screen::BackReply CoverPickerScreen::back(tk::ActContext& /*context*/) {
    controller_.close();
    return BackReply::Stay;
}

bool CoverPickerScreen::act(tk::Action action, tk::ActContext& /*context*/) {
    if (action == tk::Action::Secondary && controller_.matchable()) {
        controller_.match();
        return true;
    }
    if (action != tk::Action::Tertiary || !controller_.disconnected()) {
        return false;
    }
    controller_.connect();
    return true;
}

std::vector<tk::Hint> CoverPickerScreen::hints() const {
    std::vector<tk::Hint> hints{tk::Hint{{tk::Action::Back}, "Close"}};
    if (controller_.matchable()) {
        hints.push_back(tk::Hint{{tk::Action::Secondary}, "Match a different game"});
    }
    if (controller_.disconnected()) {
        hints.push_back(tk::Hint{{tk::Action::Tertiary}, "Connect SteamGridDB"});
    }
    return hints;
}

} // namespace opensu::app
