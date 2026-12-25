// style_picker — the interface styles side by side, each as a small picture of itself drawn from
// the player's own covers: a card on a screen of rows. Left and Right go along them, A or a press
// chooses one, and the words at the card's end say what the one looked at does.
#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/widget.hpp"

#include "config/interface_style.hpp"
#include "home_layout.hpp"
#include "library/game.hpp"
#include "screen_images.hpp"
#include "setting_row.hpp"

namespace opensu::ui {

/// The pictures the previews show: the covers of the games played last, then of any others, and
/// the first wide art among them. `shown` says which games may be.
[[nodiscard]] PreviewArt previewArtOf(const std::vector<library::Game>& games,
                                      const std::function<bool(const library::Game&)>& shown);

class StylePicker final : public gpu2d::ui::Widget {
  public:
    /// The styles in `config::allInterfaceStyles`' order, the row's chosen one marked; `picked`
    /// gets the place of the one chosen.
    StylePicker(const SettingsRow& row, ScreenImages& images,
                std::function<void(std::size_t)> picked);

    [[nodiscard]] gpu2d::ui::Size measure(gpu2d::ui::LayoutContext& context,
                                          float maxWidth) override;
    void arrange(gpu2d::ui::LayoutContext& context, const gpu2d::Rect& frame) override;
    [[nodiscard]] bool focusable() const override {
        return true;
    }
    [[nodiscard]] bool drawsFocus(const gpu2d::ui::Theme& /*theme*/) const override {
        return true;
    }
    bool act(gpu2d::ui::Action action, gpu2d::ui::ActContext& context) override;
    bool press(gpu2d::Point at, gpu2d::ui::ActContext& context) override;
    void hover(gpu2d::Point at, gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;
    void paint(gpu2d::ui::Painter& painter) const override;
    void print(gpu2d::ui::PrintContext& context) const override;

  private:
    /// How many previews stand beside each other in `width` pixels.
    [[nodiscard]] static std::size_t columnsIn(const gpu2d::ui::Theme& theme, float width);
    [[nodiscard]] std::optional<std::size_t> previewAt(gpu2d::Point at) const;
    void pick(std::size_t index);
    /// Looks at preview `index`, kept in the screen's state: the widget is built anew each frame.
    void lookAt(std::size_t index);
    void paintTiles(gpu2d::ui::Painter& painter, const Rect& box) const;
    void paintShowcase(gpu2d::ui::Painter& painter, const Rect& box) const;
    void paintWall(gpu2d::ui::Painter& painter, const Rect& box) const;
    void paintSplit(gpu2d::ui::Painter& painter, const Rect& box) const;
    /// Cover `index`, or a plain block while there is none.
    void paintCover(gpu2d::ui::Painter& painter, std::size_t index, const Rect& box,
                    float radius) const;
    /// How large the previews' covers and wide art are decoded, in pixels.
    [[nodiscard]] int coverSide() const noexcept;
    [[nodiscard]] int wideSide() const noexcept;

    ScreenImages& images_;
    std::string title_;
    PreviewArt art_;
    std::function<void(std::size_t)> picked_;
    std::size_t chosen_{};
    /// The one looked at.
    std::size_t at_{};
    /// The state of the screen it was laid out on, which outlives it.
    gpu2d::ui::ViewState* state_{nullptr};
    /// Each preview's picture as laid out, and how many are in a line.
    std::vector<Rect> pictures_;
    std::size_t columns_{1};
};

} // namespace opensu::ui
