#include "progress_screen.hpp"

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "image_view.hpp"

namespace opensu::ui {
namespace {

namespace tk = gpu2d::ui;

constexpr float coverAspect = 2.0f / 3.0f;
constexpr float coverHeight = 220.0f;

} // namespace

std::optional<std::uint64_t> ProgressScreen::revision() const {
    const ProgressCard now = card_();
    gpu2d::Fingerprint out;
    for (const std::string* text : {&now.title, &now.line, &now.leave}) {
        out.add(std::string_view{*text});
    }
    out.add(now.fraction);
    out.add(std::string_view{now.cover.string()});
    out.add(now.barWithChoices);
    out.add(now.choices.size());
    for (const ProgressChoice& choice : now.choices) {
        out.add(std::string_view{choice.id});
        out.add(std::string_view{choice.label});
    }
    return out.value();
}

std::unique_ptr<tk::Widget> ProgressScreen::build(const tk::Theme& theme) {
    const tk::Spacing& spacing = theme.spacing;
    const ProgressCard now = card_();
    auto root = std::make_unique<tk::Centre>(spacing.dialogWidth);
    root->pad(tk::Insets::all(spacing.pad));
    tk::Card& card = root->add<tk::Card>();
    card.pad(tk::Insets::symmetric(spacing.pad * 1.5f, spacing.pad * 1.4f)).space(spacing.pad);
    if (images_ != nullptr && !now.cover.empty()) {
        card.add<ImageView>(*images_, now.cover, coverAspect).fixHeight(coverHeight);
    }
    card.add<tk::Label>(now.title, tk::TextRole::Title, true);
    card.add<tk::Label>(now.line, tk::TextRole::Body, true).colour(theme.colours.inkMuted);
    if (now.choices.empty() || now.barWithChoices) {
        card.add<tk::Progress>(now.fraction);
    }
    if (!now.choices.empty()) {
        tk::ButtonRow& buttons = card.add<tk::ButtonRow>();
        buttons.space(spacing.gap * 2.0f);
        for (const ProgressChoice& choice : now.choices) {
            buttons.add<tk::Button>(choice.id, choice.label, choice.pressed);
        }
    }
    if (!now.leave.empty()) {
        card.add<tk::HintBar>();
    }
    return root;
}

void ProgressScreen::paintBackdrop(tk::Painter& painter, const gpu2d::Rect& viewport) const {
    painter.canvas.fillRect(viewport, painter.fade(painter.theme.colours.scrim));
}

tk::Screen::BackReply ProgressScreen::back(tk::ActContext& /*context*/) {
    if (!card_().leave.empty() && leave_) {
        leave_();
    }
    return BackReply::Stay;
}

std::vector<tk::Hint> ProgressScreen::hints() const {
    const std::string leave = card_().leave;
    if (leave.empty()) {
        return {};
    }
    return {tk::Hint{{tk::Action::Back}, leave}};
}

} // namespace opensu::ui
