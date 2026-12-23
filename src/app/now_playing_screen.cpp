#include "now_playing_screen.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "ui/image_view.hpp"
#include "ui/page_frame.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;

constexpr float coverAspect = 2.0f / 3.0f;
constexpr float coverHeightDp = 96.0f;
constexpr std::string_view everyProcessId = "nowPlaying/everyProcess";

/// "Here · Just started · CPU 3% · 1.2 GB", leaving out what an entry has not.
std::string lineOf(const NowPlayingEntry& entry) {
    std::string line;
    for (const std::string* part : {&entry.where, &entry.running, &entry.cost}) {
        if (part->empty()) {
            continue;
        }
        line += (line.empty() ? "" : "  \xC2\xB7  ") + *part;
    }
    return line;
}

std::string_view headingOf(TaskSection section) {
    switch (section) {
    case TaskSection::Games:
        return "Games";
    case TaskSection::Apps:
        return "Apps";
    case TaskSection::Services:
        return "Services";
    case TaskSection::Processes:
        break;
    }
    return "Every process";
}

void addEntry(tk::Column& rows, const tk::Theme& theme, const NowPlayingEntry& entry,
              NowPlayingController& controller, ui::ScreenImages& images) {
    tk::Card& card = rows.add<tk::Card>();
    card.raised();
    card.pad(tk::Insets::symmetric(theme.spacing.pad, theme.spacing.pad * 0.8f));
    tk::Row& line = card.add<tk::Row>();
    line.align(tk::Align::Centre).space(theme.spacing.pad);
    if (entry.section == TaskSection::Games) {
        line.add<ui::ImageView>(images, entry.cover, coverAspect)
            .whole(tk::Align::Centre)
            .fixHeight(coverHeightDp);
    }
    tk::Column& text = line.add<tk::Column>();
    text.space(theme.spacing.gap);
    text.grow();
    text.add<tk::Label>(entry.title, tk::TextRole::Body);
    text.add<tk::Label>(lineOf(entry), tk::TextRole::Caption);
    if (!entry.players.empty()) {
        text.add<tk::Label>(entry.players, tk::TextRole::Caption).colour(theme.colours.inkMuted);
    }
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

std::optional<std::uint64_t> NowPlayingScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(seen_(controller_.entries(), controller_.everyProcess()));
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> NowPlayingScreen::build(const tk::Theme& theme) {
    ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
    tk::List& list = ui::rowsPane(*frame.body, theme, "nowPlaying");
    const std::vector<NowPlayingEntry>& entries = controller_.entries();
    if (std::ranges::none_of(entries, [](const NowPlayingEntry& entry) {
            return entry.section == TaskSection::Games;
        })) {
        list.rows()
            .add<tk::Label>("No game is running", tk::TextRole::Heading)
            .colour(theme.colours.inkMuted);
    }
    std::optional<TaskSection> shown;
    for (const NowPlayingEntry& entry : entries) {
        if (entry.section != shown) {
            shown = entry.section;
            list.rows()
                .add<tk::Label>(std::string{headingOf(entry.section)}, tk::TextRole::Caption)
                .colour(theme.colours.inkMuted);
        }
        addEntry(list.rows(), theme, entry, controller_, images_);
    }
    // The entries come a moment after the page.
    const auto game = std::ranges::find_if(entries, [](const NowPlayingEntry& entry) {
        return entry.section == TaskSection::Games && !entry.actions.empty();
    });
    if (!gameFocused_ && game != entries.end()) {
        gameFocused_ = true;
        view().focused = nowPlayingButtonId(game->key, 0);
    }
    const bool every = controller_.everyProcess();
    // At the end of the buttons' column, so a press down from the last Stop reaches it.
    tk::Row& toggle = list.rows().add<tk::Row>();
    toggle.add<tk::Spacer>();
    toggle.add<tk::Button>(std::string{everyProcessId},
                           every ? "Show openSU's tasks only" : "Show every process",
                           [this, every] {
                               controller_.showEveryProcess(!every);
                           });
    return std::move(frame.root);
}

tk::Screen::BackReply NowPlayingScreen::back(tk::ActContext& /*context*/) {
    controller_.close();
    return BackReply::Stay;
}

bool NowPlayingScreen::act(tk::Action action, tk::ActContext& /*context*/) {
    if (action == tk::Action::Secondary) {
        controller_.showEveryProcess(!controller_.everyProcess());
        return true;
    }
    if (action != tk::Action::Menu) {
        return false;
    }
    controller_.close();
    return true;
}

std::vector<tk::Hint> NowPlayingScreen::hints() const {
    return {tk::Hint{{tk::Action::Back}, "Back"},
            tk::Hint{{tk::Action::Secondary},
                     controller_.everyProcess() ? "openSU's tasks" : "Every process"}};
}

} // namespace opensu::app
