// downloads_screen — the Downloads screen on the interface toolkit, in two tabs. Downloads has a
// card per download with its title, where it comes from, its state and figures, a progress bar
// while it is measured, and the buttons its owner allows; iiSU's Active Tasks list (`ye4`) is the
// model, the screen is openSU's own. Updates is the Updates pane (`addUpdatesPane`).
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "downloads_controller.hpp"
#include "ui/screen_stack.hpp"
#include "updates_controller.hpp"

namespace opensu::app {

class DownloadsScreen final : public gpu2d::ui::Screen {
  public:
    DownloadsScreen(DownloadsController& controller, UpdatesController& updates,
                    const ui::Chrome& chrome)
        : Screen{"downloads", "Downloads"}, controller_{controller}, updates_{updates},
          chrome_{chrome} {
    }

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] BackReply back(gpu2d::ui::ActContext& context) override;
    bool act(gpu2d::ui::Action action, gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;
    [[nodiscard]] std::string initialFocus() const override {
        return controller_.firstFocus().empty() ? tabId() : controller_.firstFocus();
    }

    /// The id of the chosen tab's widget.
    [[nodiscard]] std::string tabId() const;

  private:
    gpu2d::ui::ModelRevision<std::size_t, std::vector<ui::SettingsCategory>, std::string>
        updatesSeen_;
    gpu2d::ui::ModelRevision<std::size_t, std::vector<DownloadsEntry>> downloadsSeen_;
    DownloadsController& controller_;
    UpdatesController& updates_;
    const ui::Chrome& chrome_;
};

/// The id of button `action` on the row `key`.
[[nodiscard]] std::string downloadButtonId(const std::string& key, std::size_t action);

} // namespace opensu::app
