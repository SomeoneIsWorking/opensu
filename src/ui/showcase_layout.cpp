#include "showcase_layout.hpp"

#include <algorithm>
#include <cmath>

namespace opensu::ui {
namespace {

// The drawing's lengths at 1280 x 800, where a dp is one and a half of its pixels.
constexpr float unitsPerDp = 1.5f;
constexpr float margin = 56.0f;
constexpr float narrowMargin = 28.0f;
constexpr float narrowWidth = 720.0f;
constexpr float navMiddle = 37.0f;
constexpr float artBelowRows = 208.0f;
constexpr float logoHeight = 130.0f;
constexpr float logoWidth = 420.0f;
constexpr float logoRise = 205.0f;
constexpr float metaRise = 46.0f;
constexpr float wholeWidth = 430.0f;
constexpr float wholeTop = 76.0f;
constexpr float wholeRise = 16.0f;

// A cover at the default icon size, focused line and rest.
constexpr float drawnCover = 132.0f;
constexpr float drawnRest = 112.0f;
constexpr float drawnSquare = 150.0f;
constexpr float drawnBare = 240.0f;
constexpr float artGrow = 1.12f;
constexpr float bareGrow = 1.04f;
constexpr float nameRoom = 34.0f;
constexpr float leastAcross = 2.0f;

// A line of covers at the focused size, and what parts it from the next one's covers: room for the
// next row's title, or less where a row wraps.
constexpr float uprightAspect = 1.5f;
constexpr float drawnHeight = drawnCover * uprightAspect;
constexpr float toTitledLine = 94.0f;
constexpr float toWrappedLine = 34.0f;

// The rows stand this far above the bottom, so the next row shows; on a short window lower than
// that, as long as one whole line fits, and never so high that the name meets the sections.
constexpr float rowsFromBottom = 408.0f;
constexpr float oneLineFromBottom = 254.0f;
constexpr float roomyRowsTop = 275.0f;
constexpr float portraitShare = 0.42f;
/// Without art the rows start under the sections.
constexpr float bareRowsTop = 78.0f;
/// How far a line rises, in lines, before it is gone.
constexpr float fadeLines = 0.6f;

/// The highest the rows may start: where they do on a short window.
float leastRowsTop(float width, float height) noexcept {
    return height > width ? std::max(roomyRowsTop, height * portraitShare) : roomyRowsTop;
}

/// The width of a cover `drawn` wide, kept to where a whole line of them, `height` over its width
/// and `extra`, fits in `tall` and `leastAcross` side by side in `across`.
float coverFitting(float drawn, float tall, float aspect, float extra, float across) noexcept {
    constexpr float aroundLine = oneLineFromBottom - drawnHeight;
    const float tallest = (tall - aroundLine - extra) / aspect;
    const float widest =
        (across + ShowcaseLayout::coverGap) / leastAcross - ShowcaseLayout::coverGap;
    return std::min(drawn, std::max(std::min(tallest, widest), drawnCover));
}

/// Where the rows start with covers `taller` than the drawn ones, over `prompts`.
float rowsTopOf(float width, float height, float taller, float prompts) noexcept {
    if (height > width) {
        return leastRowsTop(width, height);
    }
    return std::max(height - rowsFromBottom - taller,
                    std::min(roomyRowsTop, height - oneLineFromBottom - taller - prompts));
}

} // namespace

ShowcaseLayout::ShowcaseLayout(const Input& input)
    : width_{input.width}, height_{input.height}, top_{input.top} {
    constexpr float leastHeight = roomyRowsTop + oneLineFromBottom;
    const float tall = std::max(input.height - input.top - input.bottom, 1.0f);
    unit_ = std::min(std::max(input.dp, 0.01f) / unitsPerDp,
                     std::max(tall - input.prompts, 1.0f) / leastHeight);
    const float prompts = input.prompts / unit_;
    const float edge = (input.width / unit_ < narrowWidth ? narrowMargin : margin) * unit_;
    left_ = input.left + edge;
    right_ = input.right + edge;
    const float width = input.width / unit_;
    const float height = tall / unit_;
    art_ = input.art;
    aspect_ = input.square ? 1.0f : uprightAspect;
    name_ = input.names ? nameRoom : 0.0f;
    const float drawn = !input.art ? drawnBare : (input.square ? drawnSquare : drawnCover);
    cover_ = coverFitting(drawn * relativeIconScale(input.iconLevel),
                          height - prompts - (art_ ? leastRowsTop(width, height) : bareRowsTop),
                          aspect_, name_, (input.width - left_ - right_) / unit_);
    rest_ = cover_ * drawnRest / drawnCover;
    rowsTop_ =
        input.top + (art_ ? rowsTopOf(width, height, taller(), prompts) : bareRowsTop) * unit_;

    const auto across = static_cast<std::size_t>(std::max(std::floor(coversAcross()), 1.0f));
    std::size_t first = 0;
    for (std::size_t row = 0; row < input.rows.size(); ++row) {
        const Row& each = input.rows[row];
        const std::size_t most = each.wraps ? across : std::max<std::size_t>(each.count, 1);
        for (std::size_t from = 0; from < each.count; from += most) {
            lines_.push_back(ShowcaseLine{.row = row,
                                          .first = first + from,
                                          .count = std::min(most, each.count - from),
                                          .titled = from == 0,
                                          .wraps = each.wraps});
        }
        first += each.count;
    }
    float top = 0.0f;
    for (const ShowcaseLine& line : lines_) {
        if (!tops_.empty()) {
            top +=
                (cover_ * aspect_ + name_ + (line.titled ? toTitledLine : toWrappedLine)) * unit_;
        }
        tops_.push_back(top);
    }
}

float ShowcaseLayout::navY() const noexcept {
    return top_ + navMiddle * unit_;
}

Rect ShowcaseLayout::art() const noexcept {
    return Rect{0.0f, 0.0f, width_,
                std::min(rowsTop_ + (artBelowRows + taller()) * unit_, height_)};
}

float ShowcaseLayout::taller() const noexcept {
    return cover_ * aspect_ + name_ - drawnHeight;
}

float ShowcaseLayout::focusGrow() const noexcept {
    return art_ ? artGrow : bareGrow;
}

Rect ShowcaseLayout::logo() const noexcept {
    return Rect{left_, art_ ? rowsTop_ - logoRise * unit_ : rowsTop_,
                std::min(logoWidth * unit_, width_ - left_ - right_), logoHeight * unit_};
}

float ShowcaseLayout::metaY() const noexcept {
    return rowsTop_ - metaRise * unit_;
}

Rect ShowcaseLayout::wholeCover() const noexcept {
    const float top = top_ + wholeTop * unit_;
    // Beside the words where there is room, else over them.
    const float beside = width_ - right_ - logo().right();
    const float bottom = beside < wholeWidth * 0.5f * unit_ ? logo().y : rowsTop_;
    const float width = std::min(wholeWidth * unit_, width_ - left_ - right_);
    return Rect{width_ - right_ - width, top, width,
                std::max(bottom - wholeRise * unit_ - top, 0.0f)};
}

std::size_t ShowcaseLayout::lineOf(std::size_t index) const noexcept {
    const auto after = std::ranges::upper_bound(lines_, index, {}, &ShowcaseLine::first);
    return after == lines_.begin() ? 0 : static_cast<std::size_t>(after - lines_.begin()) - 1;
}

float ShowcaseLayout::coversAcross() const noexcept {
    return (width_ - left_ - right_ + coverGap * unit_) / ((cover_ + coverGap) * unit_);
}

float ShowcaseLayout::keepInView(const ShowcaseLine& line, std::size_t column,
                                 float scroll) const noexcept {
    if (line.wraps) {
        return 0.0f;
    }
    const float across = std::max(coversAcross(), 1.0f);
    const auto at = static_cast<float>(column);
    const float most = std::max(static_cast<float>(line.count) - across, 0.0f);
    return std::clamp(std::clamp(scroll, std::max(at + 1.0f - across, 0.0f), at), 0.0f, most);
}

ShowcaseLayout::Place ShowcaseLayout::place(std::size_t line, float at) const noexcept {
    Place out;
    if (line >= lines_.size()) {
        return out;
    }
    const float clamped = std::clamp(at, 0.0f, static_cast<float>(lines_.size() - 1));
    const auto below = static_cast<std::size_t>(clamped);
    const std::size_t above = std::min(below + 1, lines_.size() - 1);
    const float part = clamped - static_cast<float>(below);
    // A line at rest is lower than the one with the focus, so those under it stand higher.
    const auto topOf = [&](std::size_t each) {
        const float passed = (each > below ? 1.0f - part : 0.0f) + (each > above ? part : 0.0f);
        return tops_[each] -
               (static_cast<float>(each) - passed) * (cover_ - rest_) * aspect_ * unit_;
    };
    const float scrolled = std::lerp(topOf(below), topOf(above), part);
    const float away = static_cast<float>(line) - clamped;
    out.near = std::max(1.0f - std::abs(away), 0.0f);
    out.coverWidth = std::lerp(rest_, cover_, out.near) * unit_;
    out.coverHeight = out.coverWidth * aspect_;
    out.pitch = out.coverWidth + coverGap * unit_;
    out.top = rowsTop_ + titleRise * unit_ + topOf(line) - scrolled;
    out.titleY = out.top - titleRise * unit_;
    // The focused cover grows about the line's middle, so the others stand a little lower.
    out.top += out.near * cover_ * aspect_ * (focusGrow() - 1.0f) * 0.5f * unit_;
    out.alpha = std::clamp(1.0f + away / fadeLines, 0.0f, 1.0f);
    return out;
}

SlotRange ShowcaseLayout::linesInView(float at) const noexcept {
    SlotRange out{lines_.size(), lines_.size()};
    for (std::size_t line = 0; line < lines_.size(); ++line) {
        const Place where = place(line, at);
        if (where.alpha <= 0.0f) {
            continue;
        }
        if (where.titleY >= height_) {
            break;
        }
        out.first = std::min(out.first, line);
        out.last = line + 1;
    }
    if (out.first >= out.last) {
        return SlotRange{};
    }
    return out;
}

} // namespace opensu::ui
