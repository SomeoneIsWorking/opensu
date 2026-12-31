// offer_card — one thing on offer on an interface-toolkit screen, a giveaway or a theme to get: its
// art across the top, its title, a line about it, and a badge ("Owned", "Update") at the line's
// end. A opens what `pressed` opens.
#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "gpu2d/ui/widget.hpp"

#include "screen_images.hpp"

namespace opensu::ui {

struct OfferCardText {
    std::string title;
    /// "Epic · Ends in 2 days".
    std::string line;
    /// Empty for none.
    std::string badge;
    /// The badge in the accent colour ("Owned").
    bool strongBadge{false};
};

class OfferCard final : public gpu2d::ui::Widget {
  public:
    /// The art's width over its height.
    static constexpr float artAspect = 16.0f / 9.0f;

    OfferCard(std::string id, ScreenImages& images, std::filesystem::path art, OfferCardText text,
              std::function<void()> pressed)
        : Widget{std::move(id)}, images_{images}, art_{std::move(art)}, text_{std::move(text)},
          pressed_{std::move(pressed)} {
    }

    /// Shows `icon` in the art's place while there is no picture.
    OfferCard& standIn(Icon icon) noexcept {
        standIn_ = icon;
        return *this;
    }

    /// Shows a picture about as high as wide, such as an icon, whole instead of filling the art's
    /// place with its middle.
    OfferCard& wholeIcons() noexcept {
        wholeIcons_ = true;
        return *this;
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
    std::filesystem::path art_;
    OfferCardText text_;
    std::function<void()> pressed_;
    std::optional<Icon> standIn_;
    /// As fitted to the card's width.
    std::string titleShown_;
    std::string lineShown_;
    float artWidth_{0.0f};
    bool wholeIcons_{false};
};

} // namespace opensu::ui
