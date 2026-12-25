#include "cover_wall.hpp"

#include <algorithm>
#include <cmath>

namespace opensu::ui {
namespace {

constexpr float shape = 1.5f;
constexpr std::size_t rowsWhenMany = 2;

} // namespace

CoverWall::CoverWall(const Input& input)
    : place_{input.place}, count_{input.count}, gap_{input.gap} {
    const auto share = [this](float room, std::size_t cells) {
        const auto count = static_cast<float>(cells);
        return std::max((room - (count - 1.0f) * gap_) / count, 1.0f);
    };
    const bool two = share(place_.height, rowsWhenMany) >= input.leastHeight;
    const float usual =
        std::min(share(place_.height, two ? rowsWhenMany : 1) / shape, input.mostWidth);
    // The largest at which every cover is in the place at once, when that is no less than usual.
    for (std::size_t columns = 1; columns <= std::max<std::size_t>(count_, 1); ++columns) {
        const float across = share(place_.width, columns);
        if (across < usual) {
            break;
        }
        const std::size_t lines = (std::max<std::size_t>(count_, 1) + columns - 1) / columns;
        const float width =
            std::min({across, share(place_.height, lines) / shape, input.mostWidth});
        if (width > coverWidth_) {
            coverWidth_ = width;
            columns_ = columns;
        }
    }
    if (coverWidth_ < usual) {
        // Many: whole columns to the place's edge, the covers no taller than its rows.
        columns_ = static_cast<std::size_t>(
            std::max(std::ceil((place_.width + gap_) / (usual + gap_) - 0.001f), 1.0f));
        coverWidth_ = std::min(share(place_.width, columns_), usual);
    }
    pitchX_ = coverWidth_ + gap_;
    pitchY_ = coverWidth_ * shape + gap_;
}

Rect CoverWall::cover(std::size_t index, float scroll) const noexcept {
    const auto column = static_cast<float>(index % columns_);
    const auto row = rowOf(index);
    return Rect{place_.x + column * pitchX_, place_.y + (row - scroll) * pitchY_, coverWidth_,
                coverHeight()};
}

float CoverWall::mostScroll() const noexcept {
    const float whole = static_cast<float>(rows()) * pitchY_ - gap_;
    return std::max(whole - place_.height, 0.0f) / pitchY_;
}

float CoverWall::keepInView(std::size_t index, float scroll) const noexcept {
    const auto row = rowOf(index);
    const float lowest = row - (place_.height - coverHeight()) / pitchY_;
    return std::clamp(std::min(std::max(scroll, lowest), row), 0.0f, mostScroll());
}

SlotRange CoverWall::inView(float scroll) const noexcept {
    const auto first = static_cast<std::size_t>(std::max(std::floor(scroll), 0.0f));
    const auto last =
        static_cast<std::size_t>(std::max(std::ceil(scroll + place_.height / pitchY_), 0.0f));
    return SlotRange{std::min(first * columns_, count_), std::min(last * columns_, count_)};
}

std::optional<std::size_t> CoverWall::at(float x, float y, float scroll) const noexcept {
    if (!place_.contains(x, y)) {
        return std::nullopt;
    }
    const SlotRange seen = inView(scroll);
    for (std::size_t index = seen.first; index < seen.last; ++index) {
        if (cover(index, scroll).contains(x, y)) {
            return index;
        }
    }
    return std::nullopt;
}

} // namespace opensu::ui
