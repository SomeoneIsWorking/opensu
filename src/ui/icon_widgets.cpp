#include "icon_widgets.hpp"

#include "gpu2d/ui/text_fit.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>

#include "paint.hpp"

#include "place_mark.hpp"
#include "round_shape.hpp"
#include "tile_painter.hpp"

namespace opensu::ui {
namespace {

namespace tk = gpu2d::ui;

/// An icon's side against the value text's size, and the gap beside it.
constexpr float iconShare = 1.35f;
constexpr float gapShare = 0.5f;

float iconSide(const tk::Theme& theme) noexcept {
    return theme.px(theme.type.value) * iconShare;
}

/// Draws `icon` as a mask tinted `ink` in the `side` square centred on `centre`.
void drawIcon(const tk::Painter& painter, ScreenImages& images, Icon icon, gpu2d::Point centre,
              float side, gpu2d::Colour ink) {
    const gpu2d::Texture* mask = images.icon(icon, static_cast<int>(std::lround(side)));
    if (mask == nullptr) {
        return;
    }
    painter.canvas.image(mask->view(),
                         gpu2d::Rect{0.0f, 0.0f, static_cast<float>(mask->width()),
                                     static_cast<float>(mask->height())},
                         gpu2d::Rect{centre.x - side * 0.5f, centre.y - side * 0.5f, side, side},
                         painter.fade(ink));
}

/// A picture's corner against its side.
constexpr float pictureCorner = 0.16f;
/// Initials against the mark's side.
constexpr float letterShare = 0.6f;

/// The width `count` marks take, gaps between them.
float marksWidth(float side, std::size_t count) noexcept {
    return count == 0
               ? 0.0f
               : static_cast<float>(count) * side + static_cast<float>(count - 1) * side * gapShare;
}

/// Draws one mark in the `side` square centred on `centre`: its picture in its own colours, else
/// its icon or initials in `ink`.
void drawMark(const tk::Painter& painter, ScreenImages& images, const RunnerMark& mark,
              gpu2d::Point centre, float side, gpu2d::Colour ink) {
    if (const gpu2d::Texture* picture =
            mark.picture.empty() ? nullptr : images.find(mark.picture)) {
        painter.canvas.image(
            picture->view(),
            gpu2d::Rect{0.0f, 0.0f, static_cast<float>(picture->width()),
                        static_cast<float>(picture->height())},
            gpu2d::Rect{centre.x - side * 0.5f, centre.y - side * 0.5f, side, side},
            painter.fade(gpu2d::Colour{255, 255, 255, 255}));
        return;
    }
    if (mark.icon) {
        drawIcon(painter, images, *mark.icon, centre, side, ink);
        return;
    }
    const float size = side * letterShare;
    painter.text.drawCentred(
        painter.canvas, mark.letters,
        gpu2d::Point{centre.x - painter.text.measure(mark.letters, size) * 0.5f, centre.y}, size,
        painter.fade(ink));
}

/// Draws `marks` left to right from `left`, centred on `middle`.
void drawMarks(const tk::Painter& painter, ScreenImages& images,
               const std::vector<RunnerMark>& marks, float left, float middle, float side,
               gpu2d::Colour ink) {
    float x = left + side * 0.5f;
    for (const RunnerMark& mark : marks) {
        drawMark(painter, images, mark, gpu2d::Point{x, middle}, side, ink);
        x += side * (1.0f + gapShare);
    }
}

void want(ScreenImages& images, const std::vector<RunnerMark>& marks) {
    for (const RunnerMark& mark : marks) {
        images.want(mark.picture);
    }
}

struct ChipColour {
    Icon icon;
    gpu2d::Colour colour;
};

/// What an icon's chip on a tab is filled with, so a category is known by its colour.
constexpr std::array chipColours{
    ChipColour{Icon::Palette, unpack(0x8B5CF6)},
    ChipColour{Icon::Books, unpack(0x3B82F6)},
    ChipColour{Icon::QuickSliders, unpack(0xEC4899)},
    ChipColour{Icon::QuickSound, unpack(0xF97316)},
    ChipColour{Icon::QuickPower, unpack(0xEAB308)},
    ChipColour{Icon::QuickGamepad, unpack(0xEF4444)},
    ChipColour{Icon::QuickDisplay, unpack(0x14B8A6)},
    ChipColour{Icon::QuickPlay, unpack(0xBE185D)},
    ChipColour{Icon::Nodes, unpack(0x0EA5E9)},
};
/// System's, and that of an icon without its own.
constexpr gpu2d::Colour plainChip = unpack(0x64748B);

gpu2d::Colour chipColour(Icon icon) noexcept {
    const auto found = std::ranges::find(chipColours, icon, &ChipColour::icon);
    return found == chipColours.end() ? plainChip : found->colour;
}

} // namespace

tk::Mark iconMark(ScreenImages& images, Icon icon) {
    return tk::Mark{
        [&images, icon](tk::Painter& painter, const gpu2d::Rect& box, gpu2d::Colour ink) {
            drawIcon(painter, images, icon,
                     gpu2d::Point{box.x + box.width * 0.5f, box.y + box.height * 0.5f}, box.width,
                     ink);
        },
        static_cast<std::uint64_t>(icon)};
}

tk::Mark pictureMark(ScreenImages& images, std::filesystem::path file, Icon standIn) {
    if (file.empty()) {
        return iconMark(images, standIn);
    }
    images.want(file);
    const std::uint64_t identity = std::hash<std::string>{}(file.string());
    return tk::Mark{[&images, file = std::move(file),
                     standIn](tk::Painter& painter, const gpu2d::Rect& box, gpu2d::Colour ink) {
                        if (const gpu2d::Texture* picture = images.find(file)) {
                            const RoundRect shape{Rect{box.x, box.y, box.width, box.height},
                                                  box.width * pictureCorner};
                            drawTextureRound(painter.canvas, shape, picture->view(),
                                             coverSource(static_cast<float>(picture->width()),
                                                         static_cast<float>(picture->height()),
                                                         shape.rect),
                                             painter.fade(gpu2d::Colour{255, 255, 255, 255}));
                            return;
                        }
                        drawIcon(painter, images, standIn,
                                 gpu2d::Point{box.x + box.width * 0.5f, box.y + box.height * 0.5f},
                                 box.width, ink);
                    },
                    identity};
}

tk::Mark consoleMark(ScreenImages& images, std::string system) {
    const std::uint64_t identity = std::hash<std::string>{}(system);
    return tk::Mark{
        [&images, system = std::move(system)](tk::Painter& painter, const gpu2d::Rect& box,
                                              gpu2d::Colour ink) {
            const gpu2d::Point centre{box.x + box.width * 0.5f, box.y + box.height * 0.5f};
            if (const gpu2d::Texture* glyph =
                    images.consoleGlyph(system, static_cast<int>(std::lround(box.width)))) {
                paintGlyph(painter.canvas, *glyph, centre, box.width, painter.fade(ink));
            } else {
                drawIcon(painter, images, Icon::QuickGamepad, centre, box.width, ink);
            }
        },
        identity};
}

tk::Tabs::Tab markedTab(std::string key, std::string label, ScreenImages& images, Icon icon) {
    tk::Mark mark = iconMark(images, icon);
    mark.chip = chipColour(icon);
    return tk::Tabs::Tab{std::move(key), std::move(label), std::move(mark)};
}

std::vector<RunnerMark> playMarks(const std::optional<RunnerMark>& runner, bool streams) {
    std::vector<RunnerMark> marks;
    if (runner) {
        marks.push_back(*runner);
    }
    if (streams) {
        marks.push_back(
            RunnerMark{.icon = Icon::Stream, .picture = {}, .letters = {}, .remote = true});
    }
    return marks;
}

IconItem::IconItem(std::string id, Text text, ScreenImages& images, std::vector<RunnerMark> marks)
    : Item{std::move(id), std::move(text)}, images_{images}, marks_{std::move(marks)} {
    want(images_, marks_);
}

IconItem::IconItem(std::string id, Text text, ScreenImages& images, Icon icon)
    : IconItem{
          std::move(id), std::move(text), images,
          std::vector{RunnerMark{.icon = icon, .picture = {}, .letters = {}, .remote = false}}} {
}

float IconItem::trailingWidth(tk::LayoutContext& context, float width) {
    const float side = iconSide(context.theme);
    const float marks = marksWidth(side, marks_.size());
    const float gap = side * gapShare;
    const float rest = Item::trailingWidth(context, std::max(0.0f, width - marks - gap));
    return rest + marks + (rest > 0.0f ? gap : 0.0f);
}

void IconItem::paintTrailing(tk::Painter& painter, const gpu2d::Rect& area) const {
    const float side = iconSide(painter.theme);
    const float marks = marksWidth(side, marks_.size());
    drawMarks(painter, images_, marks_, area.right() - marks, area.y + area.height * 0.5f, side,
              painter.theme.rowInk(focusedIn(painter)).words);
    const float rest = area.width - marks - side * gapShare;
    if (rest > 0.0f) {
        Item::paintTrailing(painter, gpu2d::Rect{area.x, area.y, rest, area.height});
    }
}

IconButton::IconButton(std::string id, std::string label, std::function<void()> pressed,
                       tk::ButtonKind kind, ScreenImages& images, std::vector<RunnerMark> marks)
    : Button{std::move(id), label, std::move(pressed), kind}, label_{std::move(label)},
      images_{images}, marks_{std::move(marks)} {
    want(images_, marks_);
}

tk::Size IconButton::measure(tk::LayoutContext& context, float maxWidth) {
    const tk::Size base = Button::measure(context, maxWidth);
    if (fixedWidth()) {
        return base;
    }
    const float side = iconSide(context.theme);
    const float marks = marksWidth(side, marks_.size()) + side * gapShare;
    return tk::Size{std::min(maxWidth, base.width + marks), base.height};
}

void IconButton::paint(tk::Painter& painter) const {
    const gpu2d::Colour ink = paintFace(painter);
    const tk::Theme& theme = painter.theme;
    const gpu2d::Rect& box = frame();
    const float pad = painter.px(theme.spacing.pad);
    const float side = iconSide(theme);
    const float marks = marksWidth(side, marks_.size());
    const float middle = box.y + box.height * 0.5f;
    drawMarks(painter, images_, marks_, box.right() - pad - marks, middle, side, ink);
    const float room = box.width - pad * 2.0f - (marks > 0.0f ? marks + side * gapShare : 0.0f);
    const float size = painter.px(theme.type.body);
    painter.label(tk::fitted(painter.text, label_, std::max(0.0f, room), size),
                  gpu2d::Point{box.x + pad, middle}, theme.type.body, ink);
}

tk::Size IconTab::measure(tk::LayoutContext& context, float maxWidth) {
    const float side =
        fixedWidth() ? context.theme.px(*fixedWidth()) : Button::measure(context, maxWidth).height;
    return tk::Size{std::min(maxWidth, side), side};
}

void IconTab::paint(tk::Painter& painter) const {
    const gpu2d::Colour ink = paintFace(painter);
    const gpu2d::Rect& box = frame();
    drawIcon(painter, images_, icon_,
             gpu2d::Point{box.x + box.width * 0.5f, box.y + box.height * 0.5f}, box.height * 0.55f,
             ink);
}

void IconItem::print(gpu2d::ui::PrintContext& context) const {
    for (const RunnerMark& mark : marks_) {
        mark.print(context.out);
    }
    Item::print(context);
}

void IconButton::print(gpu2d::ui::PrintContext& context) const {
    context.out.add(std::string_view{label_});
    for (const RunnerMark& mark : marks_) {
        mark.print(context.out);
    }
    Button::print(context);
}

void IconTab::print(gpu2d::ui::PrintContext& context) const {
    context.out.add(icon_);
    Button::print(context);
}

} // namespace opensu::ui
