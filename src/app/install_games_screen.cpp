#include "install_games_screen.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "search_controller.hpp"
#include "ui/image_view.hpp"
#include "ui/page_frame.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;

/// A Steam library portrait's width over its height.
constexpr float portraitAspect = 2.0f / 3.0f;
/// A cell's width in dp, which sets how many go across, and the least of them.
constexpr float cellDp = 150.0f;
constexpr std::size_t fewestAcross = 3;

/// A game's cell; the controller hears when it is drawn, which only one on screen is.
class GameCell final : public tk::CardButton {
  public:
    GameCell(InstallGamesController& controller, std::size_t index, std::string id)
        : CardButton{std::move(id),
                     [&controller, index] {
                         controller.choose(index);
                     },
                     controller.cells()[index].installing ? "Show" : "Install"},
          controller_{controller}, index_{index} {
    }

    void paint(tk::Painter& painter) const override {
        controller_.seen(index_);
        CardButton::paint(painter);
    }

  private:
    InstallGamesController& controller_;
    std::size_t index_;
};

} // namespace

std::optional<std::uint64_t> InstallGamesScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(seen_(controller_.text(), controller_.status(), controller_.cells()));
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> InstallGamesScreen::build(const tk::Theme& theme) {
    const tk::Spacing& spacing = theme.spacing;
    ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
    tk::Column& page = *frame.body;
    page.space(spacing.gap);
    page.add<tk::Label>("Install games on " + controller_.deviceName(), tk::TextRole::Title);
    page.add<tk::TextField>("install-games/search", "Search", controller_.text(),
                            [this](std::string text) {
                                controller_.edit(std::move(text));
                            })
        .placeholder("Search its games")
        .limit(searchMostLength);
    page.add<tk::Label>(controller_.status(), tk::TextRole::Caption).colour(theme.colours.inkMuted);
    tk::ScrollView& scroll = page.add<tk::ScrollView>("install-games/scroll");
    scroll.grow();
    const float wide = std::min(chrome_.width / theme.scale, ui::pageMostDp);
    const std::size_t across = std::max(fewestAcross, static_cast<std::size_t>(wide / cellDp));
    tk::Grid& grid = scroll.content<tk::Grid>("install-games/grid", across);
    grid.space(spacing.pad * 0.75f);
    grid.pad(tk::Insets::all(theme.shape.focusRing + theme.shape.focusGap));
    const std::vector<InstallGamesController::Cell>& cells = controller_.cells();
    for (std::size_t i = 0; i < cells.size(); ++i) {
        const InstallGamesController::Cell& cell = cells[i];
        GameCell& card = grid.add<GameCell>(controller_, i, "install/" + cell.gameId);
        card.pad(tk::Insets::all(spacing.gap)).space(spacing.gap * 0.5f);
        card.add<ui::ImageView>(images_, cell.cover, portraitAspect)
            .loading([coming = cell.coverComing] {
                return coming;
            })
            .standIn(ui::Icon::QuickGamepad);
        card.add<tk::Label>(cell.title, tk::TextRole::Body, true);
        card.add<tk::Label>(cell.note, tk::TextRole::Caption, true)
            .colour(cell.installing ? theme.accentInk() : theme.colours.inkMuted);
    }
    return std::move(frame.root);
}

tk::Screen::BackReply InstallGamesScreen::back(tk::ActContext& /*context*/) {
    controller_.close();
    return BackReply::Stay;
}

std::vector<tk::Hint> InstallGamesScreen::hints() const {
    return {tk::Hint{{tk::Action::Back}, "Back"}};
}

} // namespace opensu::app
