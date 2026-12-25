#include "context_menu_screen.hpp"

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "ui/picture_header.hpp"
#include "ui/row_widgets.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;

/// The card's width, in dp.
constexpr float cardDp = 300.0f;
/// The room round the rows, in dp.
constexpr float rowsPadDp = 8.0f;

} // namespace

std::optional<std::uint64_t> ContextMenuScreen::revision() const {
    return seen_(controller_.entries());
}

std::unique_ptr<tk::Widget> ContextMenuScreen::build(const tk::Theme& theme) {
    const tk::Spacing& spacing = theme.spacing;
    auto root = std::make_unique<tk::Centre>(cardDp);
    root->pad(tk::Insets::all(spacing.pad));
    tk::Card& card = root->add<tk::Card>();
    if (controller_.onGame()) {
        card.add<ui::PictureHeader>(controller_.images(), controller_.picture(), title());
    } else {
        tk::Column& head = card.add<tk::Column>();
        head.pad(tk::Insets{spacing.pad, spacing.pad, spacing.pad, 0.0f});
        head.add<tk::Label>(title(), tk::TextRole::Heading);
    }
    tk::List& list = card.add<tk::List>("menu/rows", 0.0f);
    list.grow();
    tk::Column& rows = list.rows();
    rows.pad(tk::Insets::all(rowsPadDp));
    for (const ui::SettingsRow& row : controller_.entries()) {
        ui::addRow(rows, row, controller_, controller_.images());
    }
    card.add<tk::HintBar>();
    return root;
}

void ContextMenuScreen::paintBackdrop(tk::Painter& painter, const gpu2d::Rect& viewport) const {
    painter.canvas.fillRect(viewport, painter.fade(painter.theme.colours.scrim));
}

tk::Screen::BackReply ContextMenuScreen::back(tk::ActContext& /*context*/) {
    controller_.close();
    return BackReply::Stay;
}

std::vector<tk::Hint> ContextMenuScreen::hints() const {
    return {tk::Hint{{tk::Action::Back}, "Close"}};
}

} // namespace opensu::app
