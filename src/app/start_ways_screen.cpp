#include "start_ways_screen.hpp"

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

namespace opensu::app {

namespace tk = gpu2d::ui;

std::unique_ptr<tk::Widget> StartWaysScreen::build(const tk::Theme& theme) {
    const tk::Spacing& spacing = theme.spacing;
    auto root = std::make_unique<tk::Centre>(spacing.dialogWidth);
    root->pad(tk::Insets::all(spacing.pad));
    tk::Card& card = root->add<tk::Card>();
    card.pad(tk::Insets::all(spacing.pad * 1.5f)).space(spacing.pad);
    tk::Column& words = card.add<tk::Column>();
    words.space(spacing.gap);
    words.add<tk::Label>(title(), tk::TextRole::Title, true);
    words.add<tk::Label>(question_.text, tk::TextRole::Body, true).colour(theme.colours.inkMuted);
    tk::List& ways = card.add<tk::List>("ways/list", spacing.gap);
    ways.grow();
    for (std::size_t way = 0; way < question_.answers.size(); ++way) {
        ways.rows()
            .add<tk::Item>(wayId(way),
                           tk::Item::Text{.title = question_.answers[way].label, .subtitle = {}})
            .onPress(
                [this, way] {
                    close();
                    answer_({.value = question_.answers[way].value, .keep = keep_});
                },
                "Start");
    }
    if (question_.keeps) {
        // In line with the list's rows, which it insets for their focus ring.
        tk::Column& kept = card.add<tk::Column>();
        kept.pad(tk::Insets::symmetric(theme.shape.focusRing + theme.shape.focusGap, 0.0f));
        kept.add<tk::Toggle>(keepId,
                             tk::Item::Text{.title = "Always use this option",
                                            .subtitle = "You can change it in Game settings"},
                             keep_, [this](bool on) {
                                 keep_ = on;
                             });
    }
    card.add<tk::HintBar>();
    return root;
}

void StartWaysScreen::paintBackdrop(tk::Painter& painter, const gpu2d::Rect& viewport) const {
    tk::paintScrim(painter, viewport);
}

tk::Screen::BackReply StartWaysScreen::back(tk::ActContext& /*context*/) {
    answer_({});
    return BackReply::Pop;
}

std::vector<tk::Hint> StartWaysScreen::hints() const {
    return {tk::Hint{{tk::Action::Back}, "Cancel"}};
}

} // namespace opensu::app
