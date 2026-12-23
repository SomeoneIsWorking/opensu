// achievements_screen — a game's achievements on the interface toolkit: how many are unlocked, then
// a row each with its picture, name, text and the day it was unlocked.
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "gpu2d/ui/screen.hpp"

#include "achievements_controller.hpp"

namespace opensu::app {

/// "12 of 40 unlocked".
[[nodiscard]] std::string achievementsText(const GameAchievements& achievements);

class AchievementsScreen final : public gpu2d::ui::Screen {
  public:
    AchievementsScreen(AchievementsController& controller, const ui::Chrome& chrome,
                       ui::ScreenImages& images)
        : Screen{"achievements", "Achievements"}, controller_{controller}, chrome_{chrome},
          images_{images} {
    }

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] BackReply back(gpu2d::ui::ActContext& context) override;

  private:
    AchievementsController& controller_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
};

} // namespace opensu::app
