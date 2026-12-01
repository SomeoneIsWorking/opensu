// top_bar_layout — the top bar's row and where the status pill and the launcher badges inside it
// stand, in pixels. The Hud paints from it and hit-tests against it, so both read one geometry.
#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "gpu2d/ui/widget.hpp"
#include "home_layout.hpp"
#include "top_bar_metrics.hpp"

namespace paintedwall::ui {

/// What the layout depends on.
struct TopBarFrame {
    float width{};
    float height{};
    /// Pixels per dp.
    float dp{1.0f};
    bool clockHasLetters{false};
    /// The text row's measured width in pixels (`StatusPillPainter::rowWidth`).
    float contentWidth{};
    /// Launchers shown, which take the column iiSU's bell had.
    std::size_t launchers{0};
    /// Pixels in from each window edge the row keeps clear of (a cutout, rounded corners).
    gpu2d::ui::Insets safe;
};

struct TopBarLayout {
    /// The pill, launcher column included.
    Rect status;
    StatusPillMetrics pill;
    /// The width from the pill's left edge to where the text row's padding starts.
    float launcherColumn{};
    /// One square per launcher, in order, each the badge circle's bounds.
    std::vector<Rect> launchers;
    /// The x of the line between the launchers and the clock, or 0 with no launcher.
    float divider{};
    /// The band every item in the row fills.
    float top{};
    float height{};
    /// How far a launcher's hit extends past its circle.
    float hitSlop{};

    /// The line every item in the row is centred on.
    [[nodiscard]] float centreY() const noexcept {
        return top + height * 0.5f;
    }
};

[[nodiscard]] TopBarLayout layoutTopBar(const TopBarMetrics& metrics, const TopBarFrame& frame);

} // namespace paintedwall::ui
