#include "split_layout.hpp"

#include <algorithm>
#include <cmath>

namespace opensu::ui {
namespace {

// The drawing's lengths at 1280 x 800, where a dp is one and a half of its pixels.
constexpr float unitsPerDp = 1.5f;
constexpr float listWidth = 400.0f;
constexpr float headerInset = 22.0f;
constexpr float headerTop = 9.0f;
constexpr float headerHeight = 44.0f;
constexpr float rowsTop = 62.0f;
constexpr float rowInset = 12.0f;
/// What a row is higher than its text, and its small cover.
constexpr float rowRoom = 20.0f;
constexpr float thumbRoom = 11.0f;
constexpr float thumbShape = 22.0f / 26.0f;
constexpr float thumbGap = 10.0f;
constexpr float nameEnd = 10.0f;
/// The room before the small cover for a letter, and the letter's size, in the names' size.
constexpr float letterRoom = 1.55f;
constexpr float smallShare = 0.8f;
constexpr float touchPitch = 50.0f;
constexpr float rowGap = 2.0f;
constexpr float statusInset = 24.0f;
constexpr float statusMiddle = 28.0f;
constexpr float statHeight = 69.0f;

// The page beside the list, from its cover's top to the foot of the versions.
constexpr float pageInset = 36.0f;
constexpr float pageMargin = 32.0f;
constexpr float coverWidth = 196.0f;
constexpr float coverHeight = 294.0f;
constexpr float wordsGap = 28.0f;
constexpr float artUnderCover = 138.0f;
constexpr float titleDrop = 150.0f;
constexpr float factsDrop = 188.0f;
constexpr float buttonsDrop = 226.0f;
constexpr float statsDrop = 322.0f;
constexpr float labelDrop = 420.0f;
constexpr float versionsDrop = 439.0f;
constexpr float pageFoot = 55.0f;
/// The least art over the cover.
constexpr float leastArt = 62.0f;
constexpr float besideWidth = 1050.0f;

// The page over the list, on a tall window.
constexpr float tallMargin = 24.0f;
constexpr float tallCoverTop = 110.0f;
constexpr float tallCoverWidth = 132.0f;
constexpr float tallCoverHeight = 198.0f;
constexpr float tallWordsGap = 20.0f;
constexpr float tallTitleDrop = 78.0f;
constexpr float tallFactsDrop = 112.0f;
constexpr float tallStatsGap = 20.0f;
constexpr float tallLabelGap = 24.0f;
constexpr float tallVersionsGap = 40.0f;
constexpr float tallFoot = 20.0f;
constexpr float fourAcross = 620.0f;
constexpr float overWidth = 560.0f;
/// The page and nine rows.
constexpr float overHeight = 1035.0f;

} // namespace

SplitLayout::SplitLayout(const Input& input) : tall_{input.height > input.width} {
    const float width = std::max(input.width - input.left - input.right, 1.0f);
    const float height = std::max(input.height - input.top - input.bottom, 1.0f);
    const float leastHeight = leastArt + versionsDrop + chipHeight + pageFoot;
    const float dp = std::max(input.dp, 0.01f);
    unit_ = std::min({dp / unitsPerDp, width / (tall_ ? overWidth : besideWidth),
                      height / (tall_ ? overHeight : leastHeight)});
    rowText_ = input.rowText * unit_ * unitsPerDp / dp;
    pitch_ = std::max(rowText_ + rowRoom * unit_, input.touching ? touchPitch * unit_ : 0.0f);
    rowHeight_ = pitch_ - rowGap * unit_;
    statusRight_ = input.width - input.right - statusInset * unit_;
    statusY_ = input.top + statusMiddle * unit_;
    if (tall_) {
        placeOver(input);
    } else {
        placeBeside(input);
    }
}

void SplitLayout::placeList(const Input& input, float left, float top, float width) {
    header_ = Rect{left + headerInset * unit_, top + headerTop * unit_,
                   width - 2.0f * headerInset * unit_, headerHeight * unit_};
    const float first = top + rowsTop * unit_;
    rows_ = Rect{left + rowInset * unit_, first, width - 2.0f * rowInset * unit_,
                 std::max(input.height - input.bottom - first, pitch_)};
}

void SplitLayout::placeBeside(const Input& input) {
    const float listRight = input.left + listWidth * unit_;
    panel_ = Rect{0.0f, 0.0f, listRight, input.height};
    placeList(input, input.left, input.top, listWidth * unit_);

    // The page keeps to the bottom, so a taller window gives the art more room.
    const float foot = input.height - input.bottom - pageFoot * unit_;
    const float coverTop = foot - (versionsDrop + chipHeight) * unit_;
    const float left = listRight + pageInset * unit_;
    const auto drop = [&](float by) {
        return coverTop + by * unit_;
    };
    art_ = Rect{listRight, 0.0f, input.width - listRight, drop(artUnderCover)};
    cover_ = Rect{left, coverTop, coverWidth * unit_, coverHeight * unit_};
    wordsLeft_ = cover_.right() + wordsGap * unit_;
    pageRight_ = input.width - input.right - pageMargin * unit_;
    titleY_ = drop(titleDrop);
    factsY_ = drop(factsDrop);
    buttonsTop_ = drop(buttonsDrop);
    statsTop_ = drop(statsDrop);
    versionsLabelY_ = drop(labelDrop);
    versionsTop_ = drop(versionsDrop);
}

void SplitLayout::placeOver(const Input& input) {
    const float left = input.left + tallMargin * unit_;
    const float coverTop = input.top + tallCoverTop * unit_;
    cover_ = Rect{left, coverTop, tallCoverWidth * unit_, tallCoverHeight * unit_};
    art_ = Rect{0.0f, 0.0f, input.width, coverTop + tallTitleDrop * unit_};
    wordsLeft_ = cover_.right() + tallWordsGap * unit_;
    pageRight_ = input.width - input.right - tallMargin * unit_;
    titleY_ = coverTop + tallTitleDrop * unit_;
    factsY_ = coverTop + tallFactsDrop * unit_;
    buttonsTop_ = cover_.bottom() - buttonHeight * unit_;
    statsTop_ = cover_.bottom() + tallStatsGap * unit_;
    statColumns_ = pageRight_ - left >= fourAcross * unit_ ? 4 : 2;
    const float lines = statColumns_ == 4 ? 1.0f : 2.0f;
    const float statsFoot = statsTop_ + (lines * (statHeight + gap) - gap) * unit_;
    versionsLabelY_ = statsFoot + tallLabelGap * unit_;
    versionsTop_ = statsFoot + tallVersionsGap * unit_;

    const float top = versionsTop_ + (chipHeight + tallFoot) * unit_;
    panel_ = Rect{0.0f, top, input.width, input.height - top};
    placeList(input, input.left, top, input.width - input.left - input.right);
}

Rect SplitLayout::row(std::size_t index, float scroll) const noexcept {
    return Rect{rows_.x, rows_.y + (static_cast<float>(index) - scroll) * pitch_, rows_.width,
                rowHeight_};
}

float SplitLayout::rowSmallText() const noexcept {
    return rowText_ * smallShare;
}

Rect SplitLayout::thumb(const Rect& row) const noexcept {
    const float height = rowText_ + thumbRoom * unit_;
    return Rect{row.x + rowText_ * letterRoom, row.centreY() - height * 0.5f, height * thumbShape,
                height};
}

float SplitLayout::nameLeft(const Rect& row) const noexcept {
    return thumb(row).right() + thumbGap * unit_;
}

float SplitLayout::nameRight(const Rect& row) const noexcept {
    return row.right() - nameEnd * unit_;
}

std::size_t SplitLayout::rowsInView() const noexcept {
    return static_cast<std::size_t>(std::max(std::floor(rows_.height / pitch_), 1.0f));
}

float SplitLayout::mostScroll(std::size_t count) const noexcept {
    return std::max(static_cast<float>(count) - static_cast<float>(rowsInView()), 0.0f);
}

float SplitLayout::keepInView(std::size_t index, std::size_t count, float scroll) const noexcept {
    const auto at = static_cast<float>(index);
    const float beside = rowsInView() > 2 ? 1.0f : 0.0f;
    const float highest = at - beside;
    const float lowest = at + 1.0f + beside - static_cast<float>(rowsInView());
    return std::clamp(std::min(std::max(scroll, lowest), highest), 0.0f, mostScroll(count));
}

SlotRange SplitLayout::inView(std::size_t count, float scroll) const noexcept {
    const auto first = static_cast<std::size_t>(std::max(std::floor(scroll), 0.0f));
    const auto last =
        static_cast<std::size_t>(std::max(std::ceil(scroll + rows_.height / pitch_), 0.0f));
    return SlotRange{std::min(first, count), std::min(last, count)};
}

std::optional<std::size_t> SplitLayout::rowAt(std::size_t count, float x, float y,
                                              float scroll) const noexcept {
    if (!rows_.contains(x, y)) {
        return std::nullopt;
    }
    const auto index =
        static_cast<std::size_t>(std::max(std::floor((y - rows_.y) / pitch_ + scroll), 0.0f));
    return index < count ? std::optional{index} : std::nullopt;
}

std::vector<Rect> SplitLayout::stats(std::size_t count) const {
    std::vector<Rect> out;
    if (count == 0) {
        return out;
    }
    const std::size_t columns = std::min(count, statColumns_);
    const float between = gap * unit_;
    const float width = (pageRight_ - cover_.x - between * static_cast<float>(columns - 1)) /
                        static_cast<float>(columns);
    out.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t line = i / columns;
        out.push_back(Rect{cover_.x + static_cast<float>(i % columns) * (width + between),
                           statsTop_ + static_cast<float>(line) * (statHeight + gap) * unit_, width,
                           statHeight * unit_});
    }
    return out;
}

} // namespace opensu::ui
