// split_layout — where Split's parts stand: the list of names at the left with the focused game's
// page beside it, or on a tall window the page over the list. Pure, so the style and the tests read
// one rule.
#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "home_layout.hpp"

namespace opensu::ui {

class SplitLayout {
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
        /// The size of a row's name in pixels, less where the window has no room for the whole at
        /// `dp`.
        float rowText{};
        /// Rows far enough apart for a finger.
        bool touching{false};
    };

    /// Lengths in units (`unit`), as drawn at 1280 x 800.
    static constexpr float buttonHeight = 56.0f;
    static constexpr float chipHeight = 44.0f;
    static constexpr float gap = 12.0f;

    explicit SplitLayout(const Input& input);

    /// Pixels per unit.
    [[nodiscard]] float unit() const noexcept {
        return unit_;
    }
    /// Whether the page stands over the list.
    [[nodiscard]] bool tall() const noexcept {
        return tall_;
    }

    /// The darker ground of the list, to the window's edges.
    [[nodiscard]] const Rect& panel() const noexcept {
        return panel_;
    }
    /// The line over the list: the place, how many games, the search.
    [[nodiscard]] const Rect& header() const noexcept {
        return header_;
    }
    /// What the rows scroll in.
    [[nodiscard]] const Rect& rows() const noexcept {
        return rows_;
    }
    /// From one row to the next. A scroll is in rows.
    [[nodiscard]] float pitch() const noexcept {
        return pitch_;
    }
    [[nodiscard]] Rect row(std::size_t index, float scroll) const noexcept;
    /// The size of a row's name, and of its letter or count.
    [[nodiscard]] float rowText() const noexcept {
        return rowText_;
    }
    [[nodiscard]] float rowSmallText() const noexcept;
    /// The small cover or mark in `row`, and where its name starts and the row's words end.
    [[nodiscard]] Rect thumb(const Rect& row) const noexcept;
    [[nodiscard]] float nameLeft(const Rect& row) const noexcept;
    [[nodiscard]] float nameRight(const Rect& row) const noexcept;
    /// How many rows are whole in view.
    [[nodiscard]] std::size_t rowsInView() const noexcept;
    [[nodiscard]] float mostScroll(std::size_t count) const noexcept;
    /// The scroll that keeps row `index` of `count` in view with one beside it, moved from
    /// `scroll` no further than it takes.
    [[nodiscard]] float keepInView(std::size_t index, std::size_t count,
                                   float scroll) const noexcept;
    /// The rows of `count` on the screen, those cut at an edge too.
    [[nodiscard]] SlotRange inView(std::size_t count, float scroll) const noexcept;
    [[nodiscard]] std::optional<std::size_t> rowAt(std::size_t count, float x, float y,
                                                   float scroll) const noexcept;

    /// The wide art over the page, which fades out at its foot.
    [[nodiscard]] const Rect& art() const noexcept {
        return art_;
    }
    [[nodiscard]] const Rect& cover() const noexcept {
        return cover_;
    }
    /// Where the title and what is under it start and end.
    [[nodiscard]] float wordsLeft() const noexcept {
        return wordsLeft_;
    }
    [[nodiscard]] float pageRight() const noexcept {
        return pageRight_;
    }
    /// The middle of the title's last line, and of the line under it.
    [[nodiscard]] float titleY() const noexcept {
        return titleY_;
    }
    [[nodiscard]] float factsY() const noexcept {
        return factsY_;
    }
    [[nodiscard]] float buttonsTop() const noexcept {
        return buttonsTop_;
    }
    /// The boxes of `count` things said of the game, sharing the page's width.
    [[nodiscard]] std::vector<Rect> stats(std::size_t count) const;
    /// The middle of the words over the other versions, and the top of the versions.
    [[nodiscard]] float versionsLabelY() const noexcept {
        return versionsLabelY_;
    }
    [[nodiscard]] float versionsTop() const noexcept {
        return versionsTop_;
    }
    /// Where the battery and the clock end, and their middle.
    [[nodiscard]] float statusRight() const noexcept {
        return statusRight_;
    }
    [[nodiscard]] float statusY() const noexcept {
        return statusY_;
    }

  private:
    void placeBeside(const Input& input);
    void placeOver(const Input& input);
    /// The header and the rows in the panel, from `top` down.
    void placeList(const Input& input, float left, float top, float width);

    float unit_{1.0f};
    bool tall_{false};
    Rect panel_;
    Rect header_;
    Rect rows_;
    float pitch_{1.0f};
    float rowHeight_{1.0f};
    float rowText_{1.0f};
    Rect art_;
    Rect cover_;
    float wordsLeft_{};
    float pageRight_{};
    float titleY_{};
    float factsY_{};
    float buttonsTop_{};
    float statsTop_{};
    std::size_t statColumns_{4};
    float versionsLabelY_{};
    float versionsTop_{};
    float statusRight_{};
    float statusY_{};
};

} // namespace opensu::ui
