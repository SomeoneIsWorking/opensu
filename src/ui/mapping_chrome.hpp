// mapping_chrome — the button mapping editor's card as a chrome screen of the navigator: drawn
// with its fade, and while it is up it takes every press, drag and turn of the wheel: a press works
// what is under it, a drag or the wheel scrolls the picker or the bindings.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

#include "gpu2d/ui/screen.hpp"

#include "chrome_panel.hpp"
#include "mapping_page.hpp"
#include "mapping_page_painter.hpp"
#include "panel_fade.hpp"

namespace opensu::ui {

class MappingChrome final : public gpu2d::ui::Screen {
  public:
    MappingChrome(MappingPage& page, const input::Prompts& prompts, gpu2d::ui::Typesetter& text,
                  IconAtlas& icons)
        : Screen{"mapping", "Mapping"}, page_{page}, painter_{prompts, text, icons} {
    }

    /// Draws in the interface theme's `palette`.
    void setPalette(const theme::Palette& palette) noexcept {
        painter_.setPalette(palette);
    }
    /// What follows a press on the page, once it has focused what is there; set once.
    void onPress(std::function<void(MappingPress)> pressed) {
        pressed_ = std::move(pressed);
    }
    /// Before the navigator lays it out; follows the editor opening and closing.
    void setFrame(const ChromeFrame& frame) noexcept {
        frame_ = frame;
        fade_.follow(page_.isOpen(), frame.now);
    }

    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] std::optional<std::uint64_t> revision() const override;

  private:
    class Surface;

    [[nodiscard]] Rect room() const noexcept {
        return Rect{0.0f, 0.0f, frame_.width, frame_.height};
    }
    /// Scrolls by `lines`, down when positive, once they make a whole one.
    void scroll(float lines);

    MappingPage& page_;
    std::function<void(MappingPress)> pressed_;
    /// What of a line was scrolled and not shown yet.
    float scrolled_{0.0f};
    MappingPagePainter painter_;
    PanelFade fade_{FadeSpec{110.0f, 95.0f, 0.96f, 110.0f, 0.985f}};
    ChromeFrame frame_;
};

} // namespace opensu::ui
