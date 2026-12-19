#include "downloads_screen.hpp"

#include <cstddef>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "ui/page_frame.hpp"
#include "updates_pane.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;

constexpr const char* tabsId = "tabs";
constexpr const char* downloadsTabKey = "downloads";
constexpr const char* updatesTabKey = "updates";
constexpr const char* clearEndedId = "downloads/clear";

/// "Steam  ·  Downloading  ·  42%  ·  1.2 GB of 3 GB".
std::string lineOf(const DownloadsEntry& entry) {
    std::string line = entry.source + "  ·  " + entry.state;
    if (!entry.figures.empty()) {
        line += "  ·  " + entry.figures;
    }
    return line;
}

void addEntry(tk::Column& rows, const tk::Theme& theme, const DownloadsEntry& entry,
              DownloadsController& controller) {
    tk::Card& card = rows.add<tk::Card>();
    card.raised();
    card.pad(tk::Insets::symmetric(theme.spacing.pad, theme.spacing.pad * 0.8f));
    tk::Row& line = card.add<tk::Row>();
    line.align(tk::Align::Centre).space(theme.spacing.pad);
    tk::Column& text = line.add<tk::Column>();
    text.space(theme.spacing.gap);
    text.grow();
    tk::Label& title = text.add<tk::Label>(entry.title, tk::TextRole::Body);
    tk::Label& state = text.add<tk::Label>(lineOf(entry), tk::TextRole::Caption);
    if (entry.failed) {
        state.colour(theme.colours.danger);
    }
    if (entry.ended) {
        title.colour(theme.colours.inkMuted);
    }
    if (entry.fraction) {
        text.add<tk::Progress>(static_cast<float>(*entry.fraction));
    }
    for (std::size_t i = 0; i < entry.actions.size(); ++i) {
        line.add<tk::Button>(downloadButtonId(entry.key, i), entry.actions[i],
                             [&controller, key = entry.key, i] {
                                 controller.press(key, i);
                             });
    }
}

} // namespace

std::string downloadButtonId(const std::string& key, std::size_t action) {
    return "download/" + key + "/" + std::to_string(action);
}

std::string DownloadsScreen::tabId() const {
    return std::string{tabsId} + "/" +
           (controller_.pane() == DownloadsPane::Updates ? updatesTabKey : downloadsTabKey);
}

std::optional<std::uint64_t> DownloadsScreen::revision() const {
    const bool updates = controller_.pane() == DownloadsPane::Updates;
    gpu2d::Fingerprint out;
    out.add(updates);
    out.add(updates ? updatesSeen_(updates_.pending(), updates_.tabs(), updates_.chosen())
                    : downloadsSeen_(updates_.pending(), controller_.entries()));
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> DownloadsScreen::build(const tk::Theme& theme) {
    const std::size_t pending = updates_.pending();
    std::vector<tk::Tabs::Tab> tabs{
        tk::Tabs::Tab{downloadsTabKey, "Downloads"},
        tk::Tabs::Tab{updatesTabKey, pending == 0 ? std::string{"Updates"}
                                                  : "Updates (" + std::to_string(pending) + ")"}};
    const bool updates = controller_.pane() == DownloadsPane::Updates;
    ui::TabbedPage page = ui::tabbedPage(
        theme, chrome_, tabsId, std::move(tabs), updates ? 1 : 0, [this](std::size_t index) {
            controller_.choose(index == 1 ? DownloadsPane::Updates : DownloadsPane::Downloads);
        });
    if (updates) {
        addUpdatesPane(*page.body, theme, updates_);
        return std::move(page.root);
    }
    const std::vector<DownloadsEntry>& entries = controller_.entries();
    if (entries.empty()) {
        tk::Card& pane = page.body->add<tk::Card>();
        pane.grow();
        tk::Centre& middle = pane.add<tk::Centre>(theme.spacing.dialogWidth);
        middle.grow();
        middle.add<tk::Label>("No downloads", tk::TextRole::Heading).colour(theme.colours.inkMuted);
        return std::move(page.root);
    }
    tk::List& list = ui::rowsPane(*page.body, theme, "downloads");
    if (controller_.anyEnded()) {
        list.rows().add<tk::Button>(clearEndedId, "Clear finished", [this] {
            controller_.clearEnded();
        });
    }
    for (const DownloadsEntry& entry : entries) {
        addEntry(list.rows(), theme, entry, controller_);
    }
    return std::move(page.root);
}

tk::Screen::BackReply DownloadsScreen::back(tk::ActContext& context) {
    // From a tab's contents, Back goes to the tabs first.
    if (!view().focused.starts_with(std::string{tabsId} + "/")) {
        context.focus(tabId());
        context.sound(tk::Sound::Move);
        return BackReply::Stay;
    }
    controller_.close();
    return BackReply::Stay;
}

bool DownloadsScreen::act(tk::Action action, tk::ActContext& /*context*/) {
    if (action != tk::Action::Menu) {
        return false;
    }
    controller_.close();
    return true;
}

std::vector<tk::Hint> DownloadsScreen::hints() const {
    return {tk::Hint{{tk::Action::Back}, "Back"},
            tk::Hint{{tk::Action::PreviousTab, tk::Action::NextTab}, "Tab"}};
}

} // namespace opensu::app
