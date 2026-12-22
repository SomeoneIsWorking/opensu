#include "wall_layout.hpp"

#include <algorithm>
#include <cmath>

namespace opensu::ui {
namespace {

// The drawing's lengths at 1280 x 800, where a dp is one and a half of its pixels.
constexpr float unitsPerDp = 1.5f;
constexpr float narrowWidth = 720.0f;
constexpr float coversTop = 52.0f;
constexpr float coverAspect = 1.5f;
/// From one cover to the next at the default icon size, which makes the drawing's seven columns.
constexpr float drawnPitch = 173.0f;
constexpr float leastColumns = 2.0f;

} // namespace

WallLayout::WallLayout(const Input& input)
    : height_{input.height}, unit_{std::max(input.dp, 0.01f) / unitsPerDp},
      narrow_{input.width / unit_ < narrowWidth},
      left_{input.left + (narrow_ ? 0.0f : sidebar * unit_)}, right_{input.width - input.right},
      top_{input.top}, bottom_{input.bottom}, count_{input.count} {
    const float room = std::max(right_ - left_ - gap * unit_, unit_);
    const float wanted = drawnPitch * relativeIconScale(input.iconLevel) * unit_;
    const float columns = std::max(std::round(room / wanted), leastColumns);
    columns_ = static_cast<std::size_t>(columns);
    coverWidth_ = std::max(room / columns - gap * unit_, 1.0f);
    coverHeight_ = coverWidth_ * coverAspect;
}

float WallLayout::reach() const noexcept {
    return coverHeight_ * (focusGrow - 1.0f) * 0.5f + (innerRing + outerRing) * unit_;
}

float WallLayout::mostScroll() const noexcept {
    const float end =
        top_ + (coversTop - gap) * unit_ + static_cast<float>(rows()) * pitch() + reach() + bottom_;
    return std::max(end - height_, 0.0f) / pitch();
}

float WallLayout::keepInView(std::size_t row, float scroll) const noexcept {
    if (row == 0) {
        return 0.0f;
    }
    const float top = coversTop * unit_ + static_cast<float>(row) * pitch();
    const float highest = (top - reach()) / pitch();
    const float lowest = (top_ + top + coverHeight_ + reach() - (height_ - bottom_)) / pitch();
    return std::clamp(std::min(std::max(scroll, lowest), highest), 0.0f, mostScroll());
}

float WallLayout::lineY(float scroll) const noexcept {
    return top_ + lineHeight * 0.5f * unit_ - scroll * pitch();
}

Rect WallLayout::cover(std::size_t index, float scroll) const noexcept {
    const auto column = static_cast<float>(index % columns_);
    const auto row = static_cast<float>(rowOf(index));
    return Rect{left_ + gap * unit_ + column * (coverWidth_ + gap * unit_),
                top_ + coversTop * unit_ + (row - scroll) * pitch(), coverWidth_, coverHeight_};
}

Rect WallLayout::focused(const Rect& cover, float grown) const noexcept {
    const float by = 1.0f + (focusGrow - 1.0f) * grown;
    const float width = cover.width * by;
    const float height = cover.height * by;
    const float ring = (innerRing + outerRing) * unit_;
    const float least = left_ + ring;
    const float x =
        std::clamp(cover.centreX() - width * 0.5f, least, std::max(right_ - ring - width, least));
    return Rect{std::lerp(cover.x, x, grown), cover.centreY() - height * 0.5f, width, height};
}

SlotRange WallLayout::inView(float scroll, std::size_t more) const noexcept {
    const float above = scroll - (top_ + coversTop * unit_) / pitch();
    const float extra = static_cast<float>(more);
    const auto first = static_cast<std::size_t>(std::max(std::floor(above) - extra, 0.0f));
    const auto last =
        static_cast<std::size_t>(std::max(std::ceil(above + height_ / pitch()) + extra, 0.0f));
    return SlotRange{std::min(first * columns_, count_), std::min(last * columns_, count_)};
}

std::optional<std::size_t> WallLayout::at(float x, float y, float scroll) const noexcept {
    const SlotRange seen = inView(scroll);
    for (std::size_t index = seen.first; index < seen.last; ++index) {
        if (cover(index, scroll).contains(x, y)) {
            return index;
        }
    }
    return std::nullopt;
}

} // namespace opensu::ui
