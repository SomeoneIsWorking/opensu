#include "achievements_screen.hpp"

#include <chrono>
#include <utility>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "ui/image_view.hpp"
#include "ui/moment_text.hpp"
#include "ui/page_frame.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;
using achievements::Achievement;

constexpr float pictureDp = 56.0f;

/// A row that is read: it takes the focus, so a pad scrolls the list by it, and does nothing.
class ReadRow final : public tk::Item {
  public:
    using Item::Item;
    [[nodiscard]] bool focusable() const override {
        return true;
    }
};

/// The day of `seconds` since the epoch; "Unlocked" when Steam kept none.
std::string dayText(std::int64_t seconds) {
    return seconds == 0 ? std::string{"Unlocked"}
                        : ui::momentText(
                              std::chrono::system_clock::time_point{std::chrono::seconds{seconds}})
                              .substr(0, 10);
}

} // namespace

std::optional<std::uint64_t> AchievementsScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(controller_.revision());
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> AchievementsScreen::build(const tk::Theme& theme) {
    const AchievementsView& view = controller_.view();
    ui::PageFrame<tk::Column> page = ui::pageFrame<tk::Column>(theme, chrome_);
    tk::Row& heading = page.body->add<tk::Row>();
    heading.align(tk::Align::Centre);
    heading.add<tk::Label>(view.game, tk::TextRole::Title).grow();
    heading.add<tk::Label>(achievementsText(view.achievements), tk::TextRole::Body)
        .colour(theme.colours.inkMuted);
    tk::List& list = page.body->add<tk::List>("achievements/rows", theme.spacing.gap);
    list.grow();
    for (const Achievement& one : view.achievements.list) {
        tk::Row& row = list.rows().add<tk::Row>();
        row.align(tk::Align::Centre).space(theme.spacing.gap);
        row.add<ui::ImageView>(images_, controller_.picture(one), 1.0f)
            .standIn(ui::Icon::FolderTrophy)
            .fixHeight(pictureDp)
            .fixWidth(pictureDp);
        const bool covered = controller_.covered(one);
        tk::Item& words = row.add<ReadRow>(
            "achievement/" + one.id,
            tk::Item::Text{one.title,
                           covered ? std::string{"Secret until it is unlocked"} : one.text});
        words.grow();
        if (one.unlocked) {
            words.value(dayText(*one.unlocked));
        } else if (covered) {
            words.onPress(
                [this, id = one.id] {
                    controller_.uncover(id);
                },
                "Show it");
        }
    }
    return std::move(page.root);
}

tk::Screen::BackReply AchievementsScreen::back(tk::ActContext& /*context*/) {
    controller_.close();
    return BackReply::Stay;
}

} // namespace opensu::app
