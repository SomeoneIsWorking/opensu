// home_dock — iiSU's primary navigation bar (`gh3.K`, navigation.md §1): the chosen section, the
// bar's slide in and out and its icons' pops, drawn as glass over the home screen. It is a chrome
// screen of the navigator, drawn after the scene its glass blurs; while Home is the top screen its
// tabs (a `gpu2d::ui::TabDock`) take the pointer, and resting on the bar slides it in.
#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/render_target.hpp"
#include "gpu2d/ui/screen.hpp"

#include "dock_metrics.hpp"
#include "dock_motion.hpp"
#include "dock_painter.hpp"
#include "library/sections.hpp"

namespace opensu::ui {

/// A tab as a style shows it: the tab, its name, and a folder tab's icon by name.
struct DockTab {
    library::Tab tab{};
    std::string icon{};
    std::string label{};

    bool operator==(const DockTab&) const = default;
};

class HomeDock final : public gpu2d::ui::Screen {
  public:
    using Clock = std::chrono::steady_clock;

    /// What the dock stands in this frame.
    struct Frame {
        float width{};
        float height{};
        float dp{1.0f};
        Clock::time_point now{};
        /// Whether it is drawn: Home in front, no page and no keyboard over it.
        bool shown{false};
        /// Whether its tabs take the pointer and LB and RB: Home is the top screen.
        bool live{false};
        /// The theme's glass and the ink on it.
        GlassLook look{};
    };

    HomeDock(const input::Prompts& prompts, gpu2d::ui::Typesetter& text, IconAtlas& icons);

    /// What a press on a tab chooses; set once by the app.
    void onChoose(std::function<void(const library::Tab&)> chose) {
        chose_ = std::move(chose);
    }
    /// Before the navigator lays it out.
    void setFrame(const Frame& frame) noexcept {
        frame_ = frame;
    }
    /// The scene its glass blurs, drawn this frame; null draws no glass.
    void setScene(const gpu2d::RenderTarget* scene) noexcept {
        scene_ = scene;
    }
    /// The tabs in dock order: Home, Library, then the folders shown as tabs.
    void setTabs(std::vector<DockTab> tabs);
    /// Makes `tab` the chosen one; `reveal` slides the bar in for a moment (iiSU
    /// `jk2.java:937`), as an L1 or R1 press does.
    void setSection(const library::Tab& tab, bool reveal);
    /// The chosen tab.
    [[nodiscard]] const library::Tab& section() const noexcept {
        return section_;
    }
    /// Whether the bar stays up on Library (the "Pin navigation bar" row).
    void setPinLibrary(bool pinned);
    /// The highest point this frame draws the dock at, or nothing while it is not drawn.
    [[nodiscard]] std::optional<float> top() const;

    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] std::optional<std::uint64_t> revision() const override;

  private:
    struct Geometry {
        DockMetrics metrics;
        DockLayout layout;
        DockStyle style;
    };
    [[nodiscard]] double nowMs() const noexcept;
    [[nodiscard]] Geometry geometry() const;
    /// Slides a hidden bar in while the pointer rests on it, or for longer once tapped.
    void rest(bool tapped);
    void paint(gpu2d::ui::Painter& painter, std::optional<std::size_t> hovered);

    DockPainter painter_;
    Frame frame_;
    const gpu2d::RenderTarget* scene_{};
    std::function<void(const library::Tab&)> chose_;
    std::vector<DockTab> tabs_{DockTab{.tab = {library::Section::Home}},
                               DockTab{.tab = {library::Section::Library}}};
    library::Tab section_{library::Section::Home};
    bool pinLibrary_{true};
    DockVisibility visibility_;
    std::vector<IconPop> pops_{IconPop{true}, IconPop{false}};
};

} // namespace opensu::ui
