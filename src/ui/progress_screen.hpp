// progress_screen — a card over the dimmed screen saying what is under way: its title, a line on
// how it goes and a bar, filled when the work has a measure and sweeping when it has none, or in
// the bar's place, or under it, the choices the player has. Back does the one thing the card offers
// (cancel, hide) or nothing while the work cannot be left.
#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "screen_images.hpp"

namespace opensu::ui {

/// A button of the card.
struct ProgressChoice {
    std::string id;
    std::string label;
    std::function<void()> pressed;
};

/// What the card shows now.
struct ProgressCard {
    std::string title;
    std::string line;
    /// 0 to 1; nothing when the work has no measure.
    std::optional<float> fraction;
    /// What Back does, as its prompt names it; empty when Back does nothing.
    std::string leave;
    /// A picture beside the words; empty for none.
    std::filesystem::path cover;
    /// Shown in place of the bar; empty for the bar.
    std::vector<ProgressChoice> choices;
    /// Keeps the bar above the choices.
    bool barWithChoices{false};
};

class ProgressScreen final : public gpu2d::ui::Screen {
  public:
    /// `card` is read on every build; `leave` is what Back does while the card names it; `images`
    /// brings in a card's cover, and a card with none needs no `images`.
    ProgressScreen(std::string id, std::function<ProgressCard()> card, std::function<void()> leave,
                   ScreenImages* images = nullptr)
        : Screen{std::move(id), {}}, card_{std::move(card)}, leave_{std::move(leave)},
          images_{images} {
    }

    [[nodiscard]] std::string title() const override {
        return card_().title;
    }
    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] bool overlay() const override {
        return true;
    }
    void paintBackdrop(gpu2d::ui::Painter& painter, const gpu2d::Rect& viewport) const override;
    [[nodiscard]] BackReply back(gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;

  private:
    std::function<ProgressCard()> card_;
    std::function<void()> leave_;
    ScreenImages* images_;
};

} // namespace opensu::ui
