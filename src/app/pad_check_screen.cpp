#include "pad_check_screen.hpp"

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "ui/pad_preview.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;

} // namespace

std::unique_ptr<tk::Widget> PadCheckScreen::build(const tk::Theme& theme) {
    const PadCheckCard shown = hooks_.card();
    const tk::Spacing& spacing = theme.spacing;
    auto root = std::make_unique<tk::Centre>(spacing.dialogWidth);
    root->pad(tk::Insets::all(spacing.pad));
    // The card takes the screen's height and the preview what the words and buttons leave.
    tk::Card& card = root->add<tk::Card>();
    card.grow(1.0f);
    card.pad(tk::Insets::symmetric(spacing.pad * 1.5f, spacing.pad * 1.4f)).space(spacing.pad);
    card.add<tk::Label>(shown.title, tk::TextRole::Title, true);
    card.add<tk::Label>(shown.line, tk::TextRole::Body, true);
    if (const std::optional<gamepad::PadAxes> axes = hooks_.axes()) {
        card.add<ui::PadPreview>(*axes, shown.reach).grow(1.0f);
    }
    if (!shown.reached.empty()) {
        card.add<tk::Label>(shown.reached, tk::TextRole::Body, true);
    }
    if (!shown.guide.empty()) {
        card.add<tk::Label>(shown.guide, tk::TextRole::Caption, true)
            .colour(theme.colours.inkMuted);
    }
    tk::ButtonRow& buttons = card.add<tk::ButtonRow>();
    buttons.space(spacing.gap * 2.0f);
    for (const PadCheckCard::Button& button : shown.buttons) {
        buttons.add<tk::Button>(button.id, button.label, button.pressed);
    }
    card.add<tk::HintBar>();
    return root;
}

void PadCheckScreen::paintBackdrop(tk::Painter& painter, const gpu2d::Rect& viewport) const {
    painter.canvas.fillRect(viewport, painter.fade(painter.theme.colours.scrim));
}

tk::Screen::BackReply PadCheckScreen::back(tk::ActContext& /*context*/) {
    hooks_.card().back();
    return BackReply::Stay;
}

std::vector<tk::Hint> PadCheckScreen::hints() const {
    return {tk::Hint{{tk::Action::Back}, hooks_.card().leave}};
}

} // namespace opensu::app
