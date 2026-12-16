// updates_screen — the Updates screen on the interface toolkit: a tab per kind of update down the
// side and the chosen one's rows beside them.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "ui/screen_stack.hpp"
#include "updates_controller.hpp"

namespace opensu::app {

class UpdatesScreen final : public gpu2d::ui::Screen {
  public:
    UpdatesScreen(UpdatesController& controller, const ui::Chrome& chrome)
        : Screen{"updates", "Updates"}, controller_{controller}, chrome_{chrome} {
    }

    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] BackReply back(gpu2d::ui::ActContext& context) override;
    bool act(gpu2d::ui::Action action, gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;
    [[nodiscard]] std::string initialFocus() const override {
        return tabId();
    }

    /// The id of the chosen tab's widget.
    [[nodiscard]] std::string tabId() const;

  private:
    UpdatesController& controller_;
    const ui::Chrome& chrome_;
};

} // namespace opensu::app
