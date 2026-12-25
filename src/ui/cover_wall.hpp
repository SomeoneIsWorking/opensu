// cover_wall — where upright covers stand that fill a place: a few as large as all of them fit,
// many at the size that fills it with two rows, the rest scrolled to. Pure.
#pragma once

#include <cstddef>
#include <optional>

#include "home_layout.hpp"

namespace opensu::ui {

class CoverWall {
  public:
    struct Input {
        Rect place{};
        std::size_t count{};
        float gap{};
        /// The least a cover's height is, and the most its width is, in pixels.
        float leastHeight{};
        float mostWidth{};
    };

    explicit CoverWall(const Input& input);

    [[nodiscard]] std::size_t columns() const noexcept {
        return columns_;
    }
    [[nodiscard]] float coverHeight() const noexcept {
        return pitchY_ - gap_;
    }
    /// From one row to the next. A scroll is in rows.
    [[nodiscard]] float pitch() const noexcept {
        return pitchY_;
    }
    [[nodiscard]] Rect cover(std::size_t index, float scroll) const noexcept;
    [[nodiscard]] float mostScroll() const noexcept;
    /// The scroll that keeps cover `index` whole in view, moved from `scroll` no further than it
    /// takes.
    [[nodiscard]] float keepInView(std::size_t index, float scroll) const noexcept;
    /// The covers on the screen, those cut at an edge too.
    [[nodiscard]] SlotRange inView(float scroll) const noexcept;
    [[nodiscard]] std::optional<std::size_t> at(float x, float y, float scroll) const noexcept;

  private:
    [[nodiscard]] float rowOf(std::size_t index) const noexcept {
        const std::size_t row = index / columns_;
        return static_cast<float>(row);
    }
    [[nodiscard]] std::size_t rows() const noexcept {
        return (count_ + columns_ - 1) / columns_;
    }

    Rect place_;
    std::size_t count_;
    float gap_;
    std::size_t columns_{1};
    float coverWidth_{1.0f};
    float pitchX_{1.0f};
    float pitchY_{1.0f};
};

} // namespace opensu::ui
