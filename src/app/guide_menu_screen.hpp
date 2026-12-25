// guide_menu_screen — the Guide menu on the interface toolkit: a panel down the left edge over the
// dimmed home screen or game, its places in a column and the changes made in place on a card
// beside them, scrolling when taller than the window, so Right from any place reaches the card.
// Power, Windows, Invite to play and Players each open a list over the menu.
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "guide_menu_controller.hpp"

namespace opensu::app {

class GuideMenuScreen final : public gpu2d::ui::Screen {
  public:
    explicit GuideMenuScreen(GuideMenuController& controller)
        : Screen{"guide", "Guide"}, controller_{controller} {
    }

    [[nodiscard]] std::string title() const override {
        return controller_.title();
    }
    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] gpu2d::Rect area(const gpu2d::Rect& viewport,
                                   const gpu2d::ui::Theme& theme) const override;
    [[nodiscard]] bool overlay() const override {
        return true;
    }
    void paintBackdrop(gpu2d::ui::Painter& painter, const gpu2d::Rect& viewport) const override;
    [[nodiscard]] std::string initialFocus() const override {
        return controller_.firstFocus();
    }
    bool act(gpu2d::ui::Action action, gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;

  private:
    gpu2d::ui::ModelRevision<std::string, std::vector<ui::SettingsRow>, bool> seen_;
    GuideMenuController& controller_;
};

/// A list of the menu's rows over the menu, a card with a title.
class GuideListScreen final : public gpu2d::ui::Screen {
  public:
    GuideListScreen(GuideMenuController& controller, std::string id, std::string title,
                    std::function<std::vector<ui::SettingsRow>()> rows)
        : Screen{std::move(id), std::move(title)}, controller_{controller}, rows_{std::move(rows)} {
    }

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] bool overlay() const override {
        return true;
    }
    void paintBackdrop(gpu2d::ui::Painter& painter, const gpu2d::Rect& viewport) const override;
    /// Among places, the one shown.
    [[nodiscard]] std::string initialFocus() const override;

  private:
    gpu2d::ui::ModelRevision<std::vector<ui::SettingsRow>> seen_;
    GuideMenuController& controller_;
    std::function<std::vector<ui::SettingsRow>()> rows_;
};

} // namespace opensu::app
