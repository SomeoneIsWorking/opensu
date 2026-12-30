// pad_card — one connected controller on an interface-toolkit screen: its drawing in the colour the
// player gave it, its player number, battery, name and how it is connected. The whole card lights
// up while one of its buttons is held and names the button. A opens what `pressed` opens and X does
// `secondary`; without either it only shows.
#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "gpu2d/ui/widget.hpp"

#include "screen_images.hpp"
#include "setting_row.hpp"

namespace opensu::ui {

class PadCard final : public gpu2d::ui::Widget {
  public:
    struct Actions {
        std::function<void()> pressed;
        std::function<void()> secondary;
        /// What X is called.
        std::string secondaryName;
    };

    PadCard(std::string id, ScreenImages& images, PadFacts pad, std::string name, std::string link,
            Actions actions)
        : Widget{std::move(id)}, images_{images}, pad_{std::move(pad)}, name_{std::move(name)},
          link_{std::move(link)}, actions_{std::move(actions)} {
    }

    [[nodiscard]] gpu2d::ui::Size measure(gpu2d::ui::LayoutContext& context,
                                          float maxWidth) override;
    void arrange(gpu2d::ui::LayoutContext& context, const gpu2d::Rect& frame) override;
    [[nodiscard]] bool focusable() const override {
        return static_cast<bool>(actions_.pressed);
    }
    [[nodiscard]] float cornerRadius(const gpu2d::ui::Theme& theme) const override;
    bool act(gpu2d::ui::Action action, gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;
    void paint(gpu2d::ui::Painter& painter) const override;
    void print(gpu2d::ui::PrintContext& context) const override;

  private:
    /// The drawing's texture for `box`, in the controller's colour.
    [[nodiscard]] const gpu2d::Texture* drawing(const gpu2d::Rect& box) const;

    ScreenImages& images_;
    PadFacts pad_;
    std::string name_;
    std::string link_;
    Actions actions_;
    gpu2d::Rect picture_{};
    /// As fitted to the card's width.
    std::string nameShown_;
    std::string linkShown_;
    std::string heldShown_;
};

} // namespace opensu::ui
