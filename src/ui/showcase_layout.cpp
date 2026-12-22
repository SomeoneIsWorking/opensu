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
constexpr float logoRise = 280.0f;
constexpr float metaRise = 121.0f;
constexpr float buttonRise = 92.0f;
constexpr float buttonHeight = 50.0f;
constexpr float wholeWidth = 430.0f;
constexpr float wholeTop = 76.0f;
constexpr float wholeRise = 16.0f;

// A line of covers at the focused size, and what parts it from the next one's covers: room for the
// next row's title, or less where a row wraps.
constexpr float coverAspect = 1.5f;
constexpr float toTitledLine = 94.0f;
constexpr float toWrappedLine = 34.0f;

// The rows stand this far above the bottom, so the next row shows; on a short window lower than
// that, as long as one whole line fits, and never so high that the buttons meet the sections.
constexpr float rowsFromBottom = 408.0f;
constexpr float oneLineFromBottom = 254.0f;
constexpr float roomyRowsTop = 350.0f;
constexpr float portraitShare = 0.42f;
/// How far a line rises, in lines, before it is gone.
constexpr float fadeLines = 0.6f;

float rowsTopOf(float width, float height) noexcept {
    const float shown =
        std::max(height - rowsFromBottom, std::min(roomyRowsTop, height - oneLineFromBottom));
    return height > width ? std::max(roomyRowsTop, height * portraitShare) : shown;
}

} // namespace

ShowcaseLayout::ShowcaseLayout(const Input& input)
    : width_{input.width}, height_{input.height}, top_{input.top} {
    constexpr float leastHeight = roomyRowsTop + oneLineFromBottom;
    const float tall = std::max(input.height - input.top - input.bottom, 1.0f);
    unit_ = std::min(std::max(input.dp, 0.01f) / unitsPerDp, tall / leastHeight);
    const float edge = (input.width / unit_ < narrowWidth ? narrowMargin : margin) * unit_;
    left_ = input.left + edge;
    right_ = input.right + edge;
    rowsTop_ = input.top + rowsTopOf(input.width / unit_, tall / unit_) * unit_;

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
                (coverWidth * coverAspect + (line.titled ? toTitledLine : toWrappedLine)) * unit_;
        }
        tops_.push_back(top);
    }
}

float ShowcaseLayout::navY() const noexcept {
    return top_ + navMiddle * unit_;
}

Rect ShowcaseLayout::art() const noexcept {
    return Rect{0.0f, 0.0f, width_, std::min(rowsTop_ + artBelowRows * unit_, height_)};
}

Rect ShowcaseLayout::logo() const noexcept {
    return Rect{left_, rowsTop_ - logoRise * unit_,
                std::min(logoWidth * unit_, width_ - left_ - right_), logoHeight * unit_};
}

float ShowcaseLayout::metaY() const noexcept {
    return rowsTop_ - metaRise * unit_;
}

Rect ShowcaseLayout::buttons() const noexcept {
    return Rect{left_, rowsTop_ - buttonRise * unit_, width_ - left_ - right_,
                buttonHeight * unit_};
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
    return (width_ - left_ - right_ + coverGap * unit_) / ((coverWidth + coverGap) * unit_);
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
               (static_cast<float>(each) - passed) * (coverWidth - restWidth) * coverAspect * unit_;
    };
    const float scrolled = std::lerp(topOf(below), topOf(above), part);
    const float away = static_cast<float>(line) - clamped;
    out.near = std::max(1.0f - std::abs(away), 0.0f);
    out.coverWidth = std::lerp(restWidth, coverWidth, out.near) * unit_;
    out.coverHeight = out.coverWidth * coverAspect;
    out.pitch = out.coverWidth + coverGap * unit_;
    out.top = rowsTop_ + titleRise * unit_ + topOf(line) - scrolled;
    out.titleY = out.top - titleRise * unit_;
    // The focused cover grows about the line's middle, so the others stand a little lower.
    out.top += out.near * coverWidth * coverAspect * (focusGrow - 1.0f) * 0.5f * unit_;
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
