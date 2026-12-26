// showcase_layout — where Showcase's parts stand: the art over the top, the focused game's name
// and buttons on it, and the rows of covers under them, the one with the focus at one height and
// larger than those below it. Pure, so the style and the tests read one rule.
#pragma once

#include <cstddef>
#include <vector>

#include "home_layout.hpp"
#include "icon_size.hpp"

namespace opensu::ui {

/// One line of covers: a row, or a part of one that wraps.
struct ShowcaseLine {
    std::size_t row{};
    /// Its tiles in the shelf.
    std::size_t first{};
    std::size_t count{};
    /// Whether the row's title stands over it.
    bool titled{false};
    /// Whether it is a part of a row that wraps, all of it in view.
    bool wraps{false};
};

class ShowcaseLayout {
  public:
    /// A row of the shelf.
    struct Row {
        std::size_t count{};
        bool wraps{false};
    };
    struct Input {
        float width{};
        float height{};
        float dp{1.0f};
        /// Pixels in from each edge kept clear.
        float left{};
        float top{};
        float right{};
        float bottom{};
        /// How far above `bottom` the corner prompts reach: the line with the focus stands clear of
        /// them, the next one goes on under them.
        float prompts{};
        /// iiSU's icon size level; the default one draws the drawing's covers.
        int iconLevel{defaultIconLevel};
        /// Whether the focused game's art stands over the rows; without it the covers are large.
        bool art{true};
        /// Square covers, else upright ones.
        bool square{false};
        /// Whether a name stands under each cover.
        bool names{false};
        std::vector<Row> rows;
    };

    /// Lengths in units (`unit`), as drawn at 1280 x 800.
    static constexpr float coverGap = 14.0f;
    static constexpr float titleRise = 30.0f;

    explicit ShowcaseLayout(const Input& input);

    /// Pixels per unit.
    [[nodiscard]] float unit() const noexcept {
        return unit_;
    }
    /// How much larger the focused cover stands.
    [[nodiscard]] float focusGrow() const noexcept;
    /// A cover's width on the line with the focus.
    [[nodiscard]] float coverWidth() const noexcept {
        return cover_ * unit_;
    }
    /// Where the words and the rows start, and what they keep clear of at the far edge.
    [[nodiscard]] float left() const noexcept {
        return left_;
    }
    [[nodiscard]] float right() const noexcept {
        return right_;
    }
    /// The middle of the line of sections.
    [[nodiscard]] float navY() const noexcept;
    /// The art, from the window's top.
    [[nodiscard]] Rect art() const noexcept;
    /// Where the title of the line with the focus stands.
    [[nodiscard]] float rowsTop() const noexcept {
        return rowsTop_;
    }
    /// The game's logo or name, and the middle of the line about it.
    [[nodiscard]] Rect logo() const noexcept;
    [[nodiscard]] float metaY() const noexcept;
    /// Where the cover of a game without wide art stands whole, over its blurred self.
    [[nodiscard]] Rect wholeCover() const noexcept;

    [[nodiscard]] const std::vector<ShowcaseLine>& lines() const noexcept {
        return lines_;
    }
    /// The line tile `index` is in; 0 without lines.
    [[nodiscard]] std::size_t lineOf(std::size_t index) const noexcept;
    /// How many covers of the line with the focus fit between the edges.
    [[nodiscard]] float coversAcross() const noexcept;
    /// The scroll, in covers, that keeps cover `column` of `line` in view, moved from `scroll` no
    /// further than it takes.
    [[nodiscard]] float keepInView(const ShowcaseLine& line, std::size_t column,
                                   float scroll) const noexcept;

    /// Where a line stands while the focus is at line `at`, which is between two as it moves.
    struct Place {
        /// The title's top, and the covers' box: the first one's left at no scroll.
        float titleY{};
        float top{};
        float coverWidth{};
        float coverHeight{};
        /// From one cover to the next.
        float pitch{};
        /// 1 for the line with the focus, 0 for one at rest.
        float near{};
        /// Lines the focus has passed fade out as they rise.
        float alpha{1.0f};
    };
    [[nodiscard]] Place place(std::size_t line, float at) const noexcept;
    /// The lines on the screen while the focus is at line `at`.
    [[nodiscard]] SlotRange linesInView(float at) const noexcept;

  private:
    /// How much taller a line of covers is than the drawing's, in units.
    [[nodiscard]] float taller() const noexcept;

    float width_{};
    float height_{};
    float unit_{1.0f};
    bool art_{true};
    /// A cover's height over its width.
    float aspect_{1.5f};
    /// The room for a name under each cover, in units.
    float name_{};
    /// A cover's width in units: on the line with the focus, and on one at rest.
    float cover_{};
    float rest_{};
    float left_{};
    float right_{};
    float top_{};
    float rowsTop_{};
    std::vector<ShowcaseLine> lines_;
    /// Each line's covers' top below the first line's, were each at the focused size.
    std::vector<float> tops_;
};

} // namespace opensu::ui
