// install_games_screen — a paired device's Install games page on the interface toolkit: the search
// field over a grid of covers, each over its title and what it runs as there or how its install
// stands. A asks to install one, B closes.
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "install_games_controller.hpp"
#include "ui/screen_images.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

class InstallGamesScreen final : public gpu2d::ui::Screen {
  public:
    InstallGamesScreen(InstallGamesController& controller, const ui::Chrome& chrome,
                       ui::ScreenImages& images)
        : Screen{"install-games", "Install games"}, controller_{controller}, chrome_{chrome},
          images_{images} {
    }

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] BackReply back(gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;

  private:
    gpu2d::ui::ModelRevision<std::string, std::string, std::vector<InstallGamesController::Cell>>
        seen_;
    InstallGamesController& controller_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
};

} // namespace opensu::app
