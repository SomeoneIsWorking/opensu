#include "style_picker.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>
#include <string_view>
#include <utility>

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/text_fit.hpp"

#include "round_shape.hpp"
#include "tile_painter.hpp"

namespace opensu::ui {
namespace {

namespace tk = gpu2d::ui;
using config::allInterfaceStyles;
using config::InterfaceStyle;

// Lengths in dp.
constexpr float padAbove = 14.0f;
constexpr float titleGap = 12.0f;
constexpr float pictureHeight = 60.0f;
constexpr float nameGap = 8.0f;
constexpr float previewGap = 14.0f;
constexpr float outline = 2.0f;
constexpr float narrow = 420.0f;
constexpr std::size_t wideColumns = 4;
constexpr std::size_t narrowColumns = 2;

/// A preview's own lengths, in parts of a picture this tall.
constexpr float drawnHeight = 84.0f;
constexpr float pictureRadius = 12.0f;
constexpr std::size_t tileColumns = 6;
constexpr std::size_t tileCount = 12;
constexpr std::size_t showcaseCovers = 6;
constexpr std::size_t wallColumns = 7;
constexpr std::size_t wallCovers = 14;
/// As many covers as any preview shows.
constexpr std::size_t mostCovers = std::max({tileCount, showcaseCovers, wallCovers});

constexpr Colour tilesGround = unpack(0xe9e7f2);
constexpr Colour tileBlock = unpack(0xc9c5dc);
constexpr Colour showcaseGround = unpack(0x0a121e);
constexpr Colour wallGround = unpack(0x120e1d);
constexpr Colour splitGround = unpack(0x1b1030);
constexpr std::size_t splitNames = 7;
constexpr std::size_t splitFocus = 3;
constexpr float splitPage = 0.34f;
constexpr float splitArt = 0.60f;
constexpr Colour splitLit = unpack(0xff8a1f);
constexpr float splitName = 0.25f;
constexpr float shadeFrom = 0.35f;

} // namespace

PreviewArt previewArtOf(const std::vector<library::Game>& games,
                        const std::function<bool(const library::Game&)>& shown) {
    std::vector<const library::Game*> pictured;
    for (const library::Game& game : games) {
        if (!game.artwork.empty() && shown(game)) {
            pictured.push_back(&game);
        }
    }
    std::ranges::stable_sort(pictured, std::ranges::greater{}, &library::Game::lastPlayed);
    PreviewArt art;
    for (const library::Game* game : pictured) {
        // Each cover once: a title's copies share theirs.
        if (std::ranges::find(art.covers, game->artwork) == art.covers.end()) {
            art.covers.push_back(game->artwork);
        }
        if (art.covers.size() == mostCovers) {
            break;
        }
    }
    const auto wide = std::ranges::find_if(pictured, [](const library::Game* game) {
        return !game->artworkWide.empty();
    });
    if (wide != pictured.end()) {
        art.wide = (*wide)->artworkWide;
    } else if (!art.covers.empty()) {
        art.wide = art.covers.front();
    }
    return art;
}

StylePicker::StylePicker(const SettingsRow& row, ScreenImages& images,
                         std::function<void(std::size_t)> picked)
    : Widget{row.id}, images_{images}, title_{row.label}, art_{row.previews.value_or(PreviewArt{})},
      picked_{std::move(picked)}, chosen_{row.chosen}, at_{row.chosen} {
}

std::size_t StylePicker::columnsIn(const tk::Theme& theme, float width) {
    return width < theme.px(narrow) ? narrowColumns : wideColumns;
}

tk::Size StylePicker::measure(tk::LayoutContext& context, float maxWidth) {
    const tk::Theme& theme = context.theme;
    const std::size_t columns = columnsIn(theme, maxWidth);
    const std::size_t full = (allInterfaceStyles.size() + columns - 1) / columns;
    const auto lines = static_cast<float>(full);
    const float name = context.text.lineHeight(theme.px(theme.type.caption));
    const float line = theme.px(pictureHeight + nameGap) + name;
    return tk::Size{maxWidth, theme.px(2.0f * padAbove + titleGap) +
                                  context.text.lineHeight(theme.px(theme.type.body)) +
                                  lines * line + (lines - 1.0f) * theme.px(previewGap)};
}

void StylePicker::arrange(tk::LayoutContext& context, const gpu2d::Rect& frame) {
    frame_ = frame;
    state_ = &context.state;
    if (state_->focused != id()) {
        state_->remembered.erase(id());
    } else if (const auto kept = state_->remembered.find(id()); kept != state_->remembered.end()) {
        for (std::size_t i = 0; i < allInterfaceStyles.size(); ++i) {
            at_ = config::key(allInterfaceStyles[i]) == kept->second ? i : at_;
        }
    }
    const tk::Theme& theme = context.theme;
    columns_ = columnsIn(theme, frame.width);
    const float pad = theme.px(theme.spacing.pad);
    const float gap = theme.px(previewGap);
    const float width = (frame.width - 2.0f * pad - gap * static_cast<float>(columns_ - 1)) /
                        static_cast<float>(columns_);
    const float height = theme.px(pictureHeight);
    const float line =
        height + theme.px(nameGap) + context.text.lineHeight(theme.px(theme.type.caption)) + gap;
    const float top = frame.y + theme.px(padAbove + titleGap) +
                      context.text.lineHeight(theme.px(theme.type.body));
    pictures_.clear();
    for (std::size_t i = 0; i < allInterfaceStyles.size(); ++i) {
        const std::size_t row = i / columns_;
        pictures_.push_back(Rect{frame.x + pad + static_cast<float>(i % columns_) * (width + gap),
                                 top + static_cast<float>(row) * line, width, height});
    }
    for (const std::filesystem::path& cover : art_.covers) {
        images_.want(cover, coverSide());
    }
    images_.want(art_.wide, wideSide());
}

int StylePicker::coverSide() const noexcept {
    // A portrait cover as wide as iiSU's tile.
    return static_cast<int>(std::lround(pictures_.front().height * 0.6f));
}

int StylePicker::wideSide() const noexcept {
    // Wide enough that a hero three times as wide as tall still fills the picture's height.
    return static_cast<int>(
        std::lround(std::max(pictures_.front().height * 4.0f, pictures_.front().width)));
}

std::optional<std::size_t> StylePicker::previewAt(gpu2d::Point at) const {
    for (std::size_t i = 0; i < pictures_.size(); ++i) {
        if (pictures_[i].contains(at.x, at.y)) {
            return i;
        }
    }
    return std::nullopt;
}

void StylePicker::lookAt(std::size_t index) {
    at_ = index;
    if (state_ != nullptr) {
        state_->remembered[id()] = config::key(allInterfaceStyles[index]);
    }
}

void StylePicker::pick(std::size_t index) {
    lookAt(index);
    if (index != chosen_) {
        chosen_ = index;
        picked_(index);
    }
}

bool StylePicker::act(tk::Action action, tk::ActContext& context) {
    const auto go = [this, &context](std::ptrdiff_t by) {
        const std::ptrdiff_t to = static_cast<std::ptrdiff_t>(at_) + by;
        if (to < 0 || to >= static_cast<std::ptrdiff_t>(allInterfaceStyles.size())) {
            return false;
        }
        lookAt(static_cast<std::size_t>(to));
        context.sound(tk::Sound::Move);
        return true;
    };
    switch (action) {
    case tk::Action::Left:
        return at_ % columns_ != 0 && go(-1);
    case tk::Action::Right:
        return at_ % columns_ + 1 != columns_ && go(1);
    case tk::Action::Up:
        return go(-static_cast<std::ptrdiff_t>(columns_));
    case tk::Action::Down:
        return go(static_cast<std::ptrdiff_t>(columns_));
    case tk::Action::Accept:
        pick(at_);
        return true;
    default:
        return false;
    }
}

bool StylePicker::press(gpu2d::Point at, tk::ActContext& /*context*/) {
    const std::optional<std::size_t> under = previewAt(at);
    if (!under) {
        return false;
    }
    pick(*under);
    return true;
}

void StylePicker::hover(gpu2d::Point at, tk::ActContext& /*context*/) {
    if (const std::optional<std::size_t> under = previewAt(at)) {
        lookAt(*under);
    }
}

std::vector<tk::Hint> StylePicker::hints() const {
    return {tk::Hint{{tk::Action::Accept}, "Choose"}};
}

void StylePicker::paint(tk::Painter& painter) const {
    const tk::Theme& theme = painter.theme;
    tk::paintCard(painter, frame_);
    const bool focused = painter.focused == id();
    const std::size_t said = focused ? at_ : chosen_;
    const float pad = painter.px(theme.spacing.pad);
    const float titleY = frame_.y + painter.px(padAbove) +
                         painter.text.lineHeight(painter.px(theme.type.body)) * 0.5f;
    painter.label(title_, gpu2d::Point{frame_.x + pad, titleY}, theme.type.body, theme.colours.ink);
    if (said < allInterfaceStyles.size()) {
        const InterfaceStyle style = allInterfaceStyles[said];
        const float room =
            frame_.width - 3.0f * pad - painter.text.measure(title_, painter.px(theme.type.body));
        const std::string words =
            std::string{config::label(style)} + ": " + std::string{config::summary(style)};
        painter.labelEndingAt(tk::fitted(painter.text, words, room, painter.px(theme.type.caption)),
                              gpu2d::Point{frame_.x + frame_.width - pad, titleY},
                              theme.type.caption, theme.colours.inkMuted);
    }
    const float size = painter.px(theme.type.caption);
    for (std::size_t i = 0; i < pictures_.size(); ++i) {
        const Rect& box = pictures_[i];
        switch (allInterfaceStyles[i]) {
        case InterfaceStyle::Tiles:
            paintTiles(painter, box);
            break;
        case InterfaceStyle::Showcase:
            paintShowcase(painter, box);
            break;
        case InterfaceStyle::Wall:
            paintWall(painter, box);
            break;
        case InterfaceStyle::Split:
            paintSplit(painter, box);
            break;
        }
        const RoundRect shape{box, box.height * pictureRadius / drawnHeight};
        const float width = painter.px(outline);
        if (i == chosen_) {
            const RoundRect ring = shape.grown(2.0f * width);
            painter.canvas.strokeRoundRect(onCanvas(ring.rect), ring.radius, width,
                                           painter.fade(theme.colours.accent));
        }
        const std::string_view name = config::label(allInterfaceStyles[i]);
        const float wide = painter.text.measure(name, size);
        const float line = painter.text.lineHeight(size);
        const float nameY = box.bottom() + painter.px(nameGap) + line * 0.5f;
        painter.label(name, gpu2d::Point{box.centreX() - wide * 0.5f, nameY}, theme.type.caption,
                      i == chosen_ || (focused && i == at_) ? theme.colours.ink
                                                            : theme.colours.inkMuted);
        if (focused && i == at_) {
            // Round the picture and its name, clear of the chosen one's outline.
            const RoundRect ring =
                RoundRect{Rect{box.x, box.y, box.width, nameY + line * 0.5f - box.y}, shape.radius}
                    .grown(3.0f * width);
            const float stroke = painter.px(theme.shape.focusRing);
            painter.canvas.strokeRoundRect(onCanvas(ring.grown(stroke).rect), ring.radius + stroke,
                                           stroke, painter.fade(theme.colours.focusRing));
        }
    }
}

void StylePicker::paintCover(tk::Painter& painter, std::size_t index, const Rect& box,
                             float radius) const {
    const gpu2d::Texture* cover =
        index < art_.covers.size() ? images_.find(art_.covers[index], coverSide()) : nullptr;
    if (cover == nullptr) {
        painter.canvas.fillRoundRect(onCanvas(box), radius, painter.fade(tileBlock));
        return;
    }
    drawTextureRound(
        painter.canvas, RoundRect{box, radius}, cover->view(),
        coverSource(static_cast<float>(cover->width()), static_cast<float>(cover->height()), box),
        painter.fade(white));
}

void StylePicker::paintTiles(tk::Painter& painter, const Rect& box) const {
    const float unit = box.height / drawnHeight;
    painter.canvas.fillRoundRect(onCanvas(box), pictureRadius * unit, painter.fade(tilesGround));
    const float gap = 5.0f * unit;
    const float left = box.x + 10.0f * unit;
    const float top = box.y + 16.0f * unit;
    const float width = (box.width - 20.0f * unit - gap * static_cast<float>(tileColumns - 1)) /
                        static_cast<float>(tileColumns);
    const float height = 23.5f * unit;
    for (std::size_t i = 0; i < tileCount; ++i) {
        const std::size_t row = i / tileColumns;
        const Rect tile{left + static_cast<float>(i % tileColumns) * (width + gap),
                        top + static_cast<float>(row) * (height + gap), width, height};
        paintCover(painter, i, tile, 4.0f * unit);
    }
}

void StylePicker::paintShowcase(tk::Painter& painter, const Rect& box) const {
    const float unit = box.height / drawnHeight;
    const float radius = pictureRadius * unit;
    painter.canvas.fillRoundRect(onCanvas(box), radius, painter.fade(showcaseGround));
    if (const gpu2d::Texture* wide = images_.find(art_.wide, wideSide())) {
        drawTextureRound(
            painter.canvas, RoundRect{box, radius}, wide->view(),
            coverSource(static_cast<float>(wide->width()), static_cast<float>(wide->height()), box),
            painter.fade(white));
        painter.canvas.fillRoundRect(
            onCanvas(box), radius,
            painter.fade(gpu2d::Gradient{withAlpha(showcaseGround, 0.0f), showcaseGround,
                                         gpu2d::Point{0.0f, box.y + box.height * shadeFrom},
                                         gpu2d::Point{0.0f, box.bottom()}}));
    }
    for (std::size_t i = 0; i < showcaseCovers; ++i) {
        paintCover(painter, i,
                   Rect{box.x + (8.0f + 24.0f * static_cast<float>(i)) * unit,
                        box.bottom() - 36.0f * unit, 20.0f * unit, 30.0f * unit},
                   3.0f * unit);
    }
}

void StylePicker::paintWall(tk::Painter& painter, const Rect& box) const {
    const float unit = box.height / drawnHeight;
    painter.canvas.fillRoundRect(onCanvas(box), pictureRadius * unit, painter.fade(wallGround));
    const float gap = 3.0f * unit;
    const float left = box.x + 14.0f * unit;
    const float width = (box.right() - left - gap * static_cast<float>(wallColumns)) /
                        static_cast<float>(wallColumns);
    const float height = (box.height - 3.0f * gap) * 0.5f;
    for (std::size_t i = 0; i < wallCovers; ++i) {
        const std::size_t row = i / wallColumns;
        paintCover(painter, i,
                   Rect{left + static_cast<float>(i % wallColumns) * (width + gap),
                        box.y + gap + static_cast<float>(row) * (height + gap), width, height},
                   3.0f * unit);
    }
}

void StylePicker::paintSplit(tk::Painter& painter, const Rect& box) const {
    const float unit = box.height / drawnHeight;
    const float radius = pictureRadius * unit;
    painter.canvas.fillRoundRect(onCanvas(box), radius, painter.fade(splitGround));
    if (const gpu2d::Texture* wide = images_.find(art_.wide, wideSide())) {
        const float left = box.x + box.width * splitPage;
        const Rect art{left, box.y, box.right() - left, box.height * splitArt};
        const auto width = static_cast<float>(wide->width());
        const auto height = static_cast<float>(wide->height());
        // Only the corner it shares with the picture is round.
        const ScopedClip clip{painter.canvas, art};
        const Rect wider{art.x - radius, art.y, art.width + radius, art.height + radius};
        drawTextureRound(painter.canvas, RoundRect{wider, radius}, wide->view(),
                         coverSource(width, height, wider), painter.fade(white));
    }
    for (std::size_t i = 0; i < splitNames; ++i) {
        const Rect name{box.x + 6.0f * unit, box.y + (8.0f + 10.0f * static_cast<float>(i)) * unit,
                        box.width * 0.26f, 5.0f * unit};
        painter.canvas.fillRoundRect(
            onCanvas(name), name.height * 0.5f,
            painter.fade(i == splitFocus ? splitLit : withAlpha(white, splitName)));
    }
}

void StylePicker::print(tk::PrintContext& context) const {
    context.out.add(std::string_view{title_});
    context.out.add(chosen_);
    context.out.add(at_);
    context.out.add(context.focused == id());
    for (const std::filesystem::path& cover : art_.covers) {
        context.out.add(images_.find(cover, coverSide()));
    }
    context.out.add(images_.find(art_.wide, wideSide()));
    Widget::print(context);
}

} // namespace opensu::ui
