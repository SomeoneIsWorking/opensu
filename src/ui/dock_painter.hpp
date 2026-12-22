// dock_painter — draws iiSU's primary navigation bar (`gh3.K`): a glass capsule at the bottom
// centre holding one icon per section, with the LB and RB badges on its top corners unless a finger
// or mouse leads, which taps the icons instead, or a TV remote, which has neither.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>

#include "paint.hpp"

#include "button_glyph.hpp"
#include "dock_metrics.hpp"
#include "glass.hpp"
#include "gpu2d/ui/typesetter.hpp"
#include "library/sections.hpp"
#include "vector_icon.hpp"

namespace opensu::ui {

/// One tab's icon as it is drawn now.
struct DockIcon {
    library::Section section{library::Section::Home};
    /// A folder tab's folder icon, by name (`folderIcon`).
    std::string folderIcon{};
    /// Whether it is the active section, which draws its selected icon.
    bool selected{false};
    /// The selected pop (1 to 1.06) about the icon's centre.
    float scale{1.0f};
    /// Whether the pointer is over the item.
    bool hovered{false};
};

/// How the bar is drawn this frame.
struct DockStyle {
    GlassLook look;
    float dp{1.0f};
    /// 0 (out of view) to 1; the bar slides straight down and fades as it goes.
    float progress{1.0f};
};

class DockPainter {
  public:
    DockPainter(const input::Prompts& prompts, gpu2d::ui::Typesetter& text,
                IconAtlas& icons) noexcept
        : prompts_{prompts}, icons_{icons}, glyphs_{prompts, text} {
    }

    /// The bar where this frame draws it, slid down by how far it has left.
    [[nodiscard]] static Rect barRect(const DockLayout& layout, const DockStyle& style) noexcept;
    /// The highest point this frame draws the dock at, its shoulder badges included.
    [[nodiscard]] static float top(const DockLayout& layout, const DockStyle& style) noexcept;

    /// Draws the bar of `layout`, `icons` in item order.
    /// Kept in a layer over the bar and its badges, drawn again when what it shows changes.
    void paint(Canvas& canvas, const DockLayout& layout, const DockMetrics& metrics,
               std::span<const DockIcon> icons, const DockStyle& style);

  private:
    void paintBar(Canvas& canvas, const DockLayout& layout, const DockMetrics& metrics,
                  std::span<const DockIcon> icons, const DockStyle& style);
    [[nodiscard]] static float slideOffset(const DockLayout& layout,
                                           const DockStyle& style) noexcept;

    GlassPainter glass_;
    const input::Prompts& prompts_;
    IconAtlas& icons_;
    ButtonGlyphPainter glyphs_;
    gpu2d::Layer layer_;
    std::optional<std::uint64_t> print_;
};

} // namespace opensu::ui
