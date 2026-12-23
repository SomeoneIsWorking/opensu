// list_layout — Home's list with details: a column of even rows beside the focused game's pane,
// laid out for a focus position that moves continuously. Pure arithmetic: nothing here draws.
#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "home_layout.hpp"
#include "icon_size.hpp"

namespace opensu::ui {

/// What the list is laid out from. It places only the rows reaching the band and half a band beyond
/// it each way (so artwork is ready before a row scrolls in); its cost follows the canvas, not the
/// tile count.
struct ListInput {
    float width{};
    float height{};
    /// How many tiles the list holds.
    std::size_t count{};
    /// The focus position in tiles, fractional while it moves; clamped to the tiles.
    float focus{};
    /// iiSU's icon size level, 1 to 20 (`xmbIconSizeLevel`, default 9).
    int iconLevel{defaultIconLevel};
    /// Pixels per dp.
    float dp{1.0f};
    /// Pixels the shell's chrome takes at each edge.
    float topInset{};
    float bottomInset{};
    float leftInset{};
    float rightInset{};
};

/// Home's list with details: even rows down the left of the band between the bars, scrolled so
/// the focused row stands two fifths of the way down once there are rows above it, and the pane
/// right of them where the focused game's details stand.
class ListLayout {
  public:
    explicit ListLayout(const ListInput& input);

    /// The placed rows' rectangles, in tile order from `first()`.
    [[nodiscard]] const std::vector<Rect>& rects() const noexcept {
        return rects_;
    }
    [[nodiscard]] std::size_t first() const noexcept {
        return first_;
    }
    /// The tile whose row is under the point.
    [[nodiscard]] std::optional<std::size_t> rowAt(float x, float y) const noexcept;
    /// The square a row's art stands in, at its left.
    [[nodiscard]] static Rect artOf(const Rect& row) noexcept;
    /// The column the rows show in; a row past it is cut there.
    [[nodiscard]] const Rect& column() const noexcept {
        return column_;
    }
    /// Where the focused game's details stand.
    [[nodiscard]] const Rect& details() const noexcept {
        return details_;
    }
    [[nodiscard]] const Rect& scrollTrack() const noexcept {
        return scrollTrack_;
    }
    [[nodiscard]] float rowHeight() const noexcept {
        return rowHeight_;
    }
    [[nodiscard]] float pitch() const noexcept {
        return rowHeight_ + gap_;
    }
    [[nodiscard]] float dp() const noexcept {
        return dp_;
    }

  private:
    float dp_{1.0f};
    float rowHeight_{};
    float gap_{};
    Rect column_;
    Rect details_;
    Rect scrollTrack_;
    std::size_t first_{};
    std::vector<Rect> rects_;
};

} // namespace opensu::ui
