// wall_layout — where Wall's covers stand: as many columns as fit between the sidebar and the far
// edge, one thin line over them that scrolls away with them. A narrow window has no sidebar beside
// the covers. Pure, so the style and the tests read one rule.
#pragma once

#include <cstddef>
#include <optional>

#include "home_layout.hpp"
#include "icon_size.hpp"

namespace opensu::ui {

class WallLayout {
  public:
    struct Input {
        float width{};
        float height{};
        float dp{1.0f};
        /// Pixels in from each edge kept clear.
        float left{};
        float top{};
        float right{};
        float bottom{};
        int iconLevel{defaultIconLevel};
        std::size_t count{};
    };

    /// Lengths in units (`unit`), as drawn at 1280 x 800.
    static constexpr float sidebar = 60.0f;
    static constexpr float lineHeight = 46.0f;
    static constexpr float gap = 8.0f;
    /// The focused cover: how much larger it stands, and its outline's two bands.
    static constexpr float focusGrow = 1.07f;
    static constexpr float innerRing = 3.0f;
    static constexpr float outerRing = 4.0f;

    explicit WallLayout(const Input& input);

    /// Pixels per unit.
    [[nodiscard]] float unit() const noexcept {
        return unit_;
    }
    /// Whether the window is too narrow for the sidebar to stand beside the covers.
    [[nodiscard]] bool narrow() const noexcept {
        return narrow_;
    }
    /// Where the covers' part of the window starts.
    [[nodiscard]] float left() const noexcept {
        return left_;
    }
    [[nodiscard]] std::size_t columns() const noexcept {
        return columns_;
    }
    [[nodiscard]] std::size_t rows() const noexcept {
        return (count_ + columns_ - 1) / columns_;
    }
    [[nodiscard]] std::size_t rowOf(std::size_t index) const noexcept {
        return index / columns_;
    }
    /// From one row to the next, in pixels. A scroll is in rows.
    [[nodiscard]] float pitch() const noexcept {
        return coverHeight_ + gap * unit_;
    }
    [[nodiscard]] float mostScroll() const noexcept;
    /// The scroll that keeps `row` whole in view with its outline, moved from `scroll` no further
    /// than it takes; the first row brings the line back.
    [[nodiscard]] float keepInView(std::size_t row, float scroll) const noexcept;

    /// The middle of the line over the covers.
    [[nodiscard]] float lineY(float scroll) const noexcept;
    [[nodiscard]] Rect cover(std::size_t index, float scroll) const noexcept;
    /// `cover` grown by `grown` (0 to 1) of the focused size, its outline kept in the window.
    [[nodiscard]] Rect focused(const Rect& cover, float grown) const noexcept;
    /// The tiles of the rows on the screen and `more` rows either side.
    [[nodiscard]] SlotRange inView(float scroll, std::size_t more = 0) const noexcept;
    [[nodiscard]] std::optional<std::size_t> at(float x, float y, float scroll) const noexcept;

  private:
    /// How far the focused cover and its outline reach past the cover's top and bottom.
    [[nodiscard]] float reach() const noexcept;

    float height_{};
    float unit_{1.0f};
    bool narrow_{false};
    float left_{};
    float right_{};
    float top_{};
    float bottom_{};
    std::size_t count_{};
    std::size_t columns_{1};
    float coverWidth_{};
    float coverHeight_{};
};

} // namespace opensu::ui
