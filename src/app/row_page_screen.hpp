// row_page_screen — a page of rows on the interface toolkit, outside Settings: its title beside
// the rows, or above them on a narrow screen. The rows come from the page's source each build and
// go to its actions; Library's Add page, the integration wizard's steps and the folder pages are
// these. Given the screen's images, a row's icon is drawn before its label.
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "gpu2d/ui/screen.hpp"

#include "ui/row_widgets.hpp"
#include "ui/screen_images.hpp"
#include "ui/screen_stack.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class RowPageScreen final : public gpu2d::ui::Screen {
  public:
    /// The page as it stands now.
    using Source = std::function<ui::SettingsCategory()>;
    /// Called when Back leaves the page; not when it is closed for the player.
    using Left = std::function<void()>;

    RowPageScreen(std::string id, Source source, ui::RowActions& actions, const ui::Chrome& chrome,
                  Left left = {}, ui::ScreenImages* images = nullptr)
        : Screen{std::move(id), {}}, source_{std::move(source)}, left_{std::move(left)},
          actions_{actions}, chrome_{chrome}, images_{images} {
    }

    [[nodiscard]] std::string title() const override {
        return title_;
    }
    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] BackReply back(gpu2d::ui::ActContext& context) override;

  private:
    gpu2d::ui::ModelRevision<ui::SettingsCategory> seen_;
    Source source_;
    Left left_;
    ui::RowActions& actions_;
    const ui::Chrome& chrome_;
    /// Where row icons come from; null on a page without them.
    ui::ScreenImages* images_;
    /// The page's title as last built.
    std::string title_;
};

} // namespace opensu::app
