// pad_check_screen — a pad's sticks and triggers drawn live as games get them (`ui::PadPreview`),
// under a line and buttons its owner gives on every build: the calibration's steps, each moved on
// with a button while the preview shows the measurement taking effect, then Keep, Calibrate again
// and Undo; or, opened to check, Keep and Calibrate. Each stick's circle traces how far it has
// reached in every direction. Back does what the card names.
#pragma once

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "gamepad/pad_translator.hpp"
#include "gamepad/stick_reach.hpp"

namespace opensu::app {

/// What the screen shows under the preview now.
struct PadCheckCard {
    struct Button {
        std::string id;
        std::string label;
        std::function<void()> pressed;
    };

    std::string title;
    /// What to do now, or how the calibration went.
    std::string line;
    /// What to look for in the preview; empty for none.
    std::string guide;
    /// How far each stick (left, right) has reached, drawn in its circle.
    std::array<gamepad::StickReach, 2> reach{};
    /// The weakest direction each stick has reached; empty for none.
    std::string reached;
    std::vector<Button> buttons;
    /// What Back does, and its hint's word.
    std::function<void()> back;
    std::string leave;
};

class PadCheckScreen final : public gpu2d::ui::Screen {
  public:
    struct Hooks {
        /// The pad's sticks and triggers now; nothing once it is gone.
        std::function<std::optional<gamepad::PadAxes>()> axes;
        std::function<PadCheckCard()> card;
    };

    PadCheckScreen(std::string id, const std::string& name, Hooks hooks)
        : Screen{std::move(id), "Check " + name}, hooks_{std::move(hooks)} {
    }

    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] bool overlay() const override {
        return true;
    }
    void paintBackdrop(gpu2d::ui::Painter& painter, const gpu2d::Rect& viewport) const override;
    [[nodiscard]] BackReply back(gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;

  private:
    Hooks hooks_;
};

} // namespace opensu::app
