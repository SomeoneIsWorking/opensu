#include "now_playing_screen.hpp"

#include <cstddef>

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "ui/image_view.hpp"
#include "ui/page_frame.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;

constexpr float coverAspect = 2.0f / 3.0f;
constexpr float coverHeightDp = 96.0f;

void addEntry(tk::Column& rows, const tk::Theme& theme, const NowPlayingEntry& entry,
              NowPlayingController& controller, ui::ScreenImages& images) {
    tk::Card& card = rows.add<tk::Card>();
    card.raised();
    card.pad(tk::Insets::symmetric(theme.spacing.pad, theme.spacing.pad * 0.8f));
    tk::Row& line = card.add<tk::Row>();
    line.align(tk::Align::Centre).space(theme.spacing.pad);
    line.add<ui::ImageView>(images, entry.cover, coverAspect)
        .whole(tk::Align::Centre)
        .fixHeight(coverHeightDp);
    tk::Column& text = line.add<tk::Column>();
    text.space(theme.spacing.gap);
    text.grow();
    text.add<tk::Label>(entry.title, tk::TextRole::Body);
    text.add<tk::Label>(entry.where + "  ·  " + entry.running, tk::TextRole::Caption);
    text.add<tk::Label>(entry.players, tk::TextRole::Caption).colour(theme.colours.inkMuted);
    for (std::size_t i = 0; i < entry.actions.size(); ++i) {
        line.add<tk::Button>(nowPlayingButtonId(entry.key, i), std::string{label(entry.actions[i])},
                             [&controller, key = entry.key, i] {
                                 controller.press(key, i);
                             });
    }
}

} // namespace

std::string nowPlayingButtonId(const std::string& key, std::size_t action) {
    return "nowPlaying/" + key + "/" + std::to_string(action);
}

std::unique_ptr<tk::Widget> NowPlayingScreen::build(const tk::Theme& theme) {
    ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
    const std::vector<NowPlayingEntry>& entries = controller_.entries();
    if (entries.empty()) {
        tk::Card& pane = frame.body->add<tk::Card>();
        pane.grow();
        tk::Centre& middle = pane.add<tk::Centre>(theme.spacing.dialogWidth);
        middle.grow();
        middle.add<tk::Label>("Nothing is running", tk::TextRole::Heading)
            .colour(theme.colours.inkMuted);
        return std::move(frame.root);
    }
    tk::List& list = ui::rowsPane(*frame.body, theme, "nowPlaying");
    for (const NowPlayingEntry& entry : entries) {
        addEntry(list.rows(), theme, entry, controller_, images_);
    }
    return std::move(frame.root);
}

tk::Screen::BackReply NowPlayingScreen::back(tk::ActContext& /*context*/) {
    controller_.close();
    return BackReply::Stay;
}

bool NowPlayingScreen::act(tk::Action action, tk::ActContext& /*context*/) {
    if (action != tk::Action::Menu) {
        return false;
    }
    controller_.close();
    return true;
}

std::vector<tk::Hint> NowPlayingScreen::hints() const {
    return {tk::Hint{{tk::Action::Back}, "Back"}};
}

} // namespace opensu::app
