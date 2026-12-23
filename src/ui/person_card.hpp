// person_card — a person on an interface-toolkit screen: their picture at the start, with a
// dot in the colour of how they are, beside their name and a line, and a badge at the end. A does
// what `pressed` does.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "gpu2d/ui/widget.hpp"

#include "screen_images.hpp"

namespace opensu::ui {

/// How a person is, for the dot's colour.
enum class Presence : std::uint8_t { Offline, Online, Away, Playing };

/// The colour of `presence`.
[[nodiscard]] gpu2d::Colour presenceColour(const gpu2d::ui::Theme& theme,
                                           Presence presence) noexcept;

struct PersonCardText {
    std::string name;
    std::string line;
    /// Empty for none.
    std::string badge;
};

class PersonCard final : public gpu2d::ui::Widget {
  public:
    PersonCard(std::string id, ScreenImages& images, std::filesystem::path picture,
               Presence presence, PersonCardText text, std::function<void()> pressed)
        : Widget{std::move(id)}, images_{images}, picture_{std::move(picture)}, presence_{presence},
          text_{std::move(text)}, pressed_{std::move(pressed)} {
    }

    [[nodiscard]] gpu2d::ui::Size measure(gpu2d::ui::LayoutContext& context,
                                          float maxWidth) override;
    void arrange(gpu2d::ui::LayoutContext& context, const gpu2d::Rect& frame) override;
    [[nodiscard]] bool focusable() const override {
        return true;
    }
    [[nodiscard]] float cornerRadius(const gpu2d::ui::Theme& theme) const override;
    bool act(gpu2d::ui::Action action, gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;
    void paint(gpu2d::ui::Painter& painter) const override;
    void print(gpu2d::ui::PrintContext& context) const override;

  private:
    ScreenImages& images_;
    std::filesystem::path picture_;
    Presence presence_;
    PersonCardText text_;
    std::function<void()> pressed_;
    /// As fitted to the card's width.
    std::string nameShown_;
    std::string lineShown_;
};

} // namespace opensu::ui
