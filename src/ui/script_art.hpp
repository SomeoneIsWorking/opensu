// script_art — what a theme's script draws (`theme::ThemeScript`), in pixels. A layer's script runs
// when the window or the layout changes and its geometry is kept, so other frames only draw it. A
// script that fails is dropped for the run, and the theme goes on without it.
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <variant>
#include <vector>

#include "gpu2d/canvas.hpp"

#include "paint.hpp"
#include "theme/interface_theme.hpp"
#include "theme/theme_script.hpp"

namespace opensu::ui {

class ScriptArt {
  public:
    void setTheme(const theme::InterfaceTheme& tokens);

    [[nodiscard]] bool draws(theme::ScriptLayer layer) const noexcept;

    /// How a layer is drawn; lengths in pixels.
    struct Look {
        float width{};
        float height{};
        float dp{1.0f};
        /// Where Showcase's rows start.
        float rows{};
        const theme::Palette& palette;
        float alpha{1.0f};
    };
    void paint(Canvas& canvas, theme::ScriptLayer layer, const Look& look);

    /// Moves on with every theme and with a script that failed.
    [[nodiscard]] std::uint64_t revision() const noexcept {
        return revision_;
    }
    /// Why the script was dropped, once; empty otherwise.
    [[nodiscard]] std::string takeFault();

    struct Mesh {
        std::vector<gpu2d::Vertex> vertices;
        std::vector<std::uint32_t> indices;
    };
    struct Panel {
        gpu2d::Rect rect;
        float radius{};
        gpu2d::Gradient gradient;
    };
    using Pieces = std::vector<std::variant<Mesh, Panel>>;

  private:
    struct Kept {
        theme::Stage stage;
        theme::Drawing drawing;
        bool drawn{false};
        Pieces pieces;
        theme::Palette palette;
        float dp{};
        float alpha{};
    };
    void drop(const std::string& why);

    std::unique_ptr<theme::ThemeScript> script_;
    std::array<Kept, theme::scriptLayers.size()> kept_;
    std::string name_;
    bool dark_{false};
    std::string fault_;
    std::uint64_t revision_{0};
};

/// `drawing` in pixels, its edges softened over one, each run of shapes one mesh.
[[nodiscard]] ScriptArt::Pieces piecesOf(const theme::Drawing& drawing,
                                         const ScriptArt::Look& look);

} // namespace opensu::ui
