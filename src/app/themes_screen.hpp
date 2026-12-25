// themes_screen — Get more themes on the interface toolkit: every theme there is to get as a card
// (its picture, name, author and note, and how it stands here) in a grid; A opens its page, X reads
// the list again. A theme's page shows the picture large beside what it is, with the buttons that
// fit how it stands: Get, Update, Use, Remove, or Cancel while it downloads.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "themes_controller.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

class ThemesScreen final : public gpu2d::ui::Screen {
  public:
    ThemesScreen(ThemesController& controller, const ui::Chrome& chrome, ui::ScreenImages& images);

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    bool act(gpu2d::ui::Action action, gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;

  private:
    ThemesController& controller_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
};

/// One theme's page, by its id; it closes when the theme is no longer offered.
class ThemeDetails final : public gpu2d::ui::Screen {
  public:
    ThemeDetails(ThemesController& controller, const ui::Chrome& chrome, ui::ScreenImages& images,
                 const theme::CatalogueTheme& theme);

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] std::string initialFocus() const override;

  private:
    void addPicture(gpu2d::ui::Column& column, const OfferedTheme& offered);
    void addFacts(gpu2d::ui::Column& column, const gpu2d::ui::Theme& theme,
                  const OfferedTheme& offered);
    void addButtons(gpu2d::ui::Column& column, const gpu2d::ui::Theme& theme,
                    const OfferedTheme& offered);

    ThemesController& controller_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
    std::string id_;
};

} // namespace opensu::app
