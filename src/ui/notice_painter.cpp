#include "notice_painter.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "gpu2d/ui/text_fit.hpp"

#include "tile_painter.hpp"

namespace opensu::ui {
namespace {

constexpr float widthDp = 380.0f;
constexpr float marginDp = 24.0f;
constexpr float paddingDp = 14.0f;
constexpr float cornerDp = 18.0f;
constexpr float pictureDp = 60.0f;
constexpr float pictureCornerDp = 8.0f;
constexpr float gapDp = 14.0f;
constexpr float headSp = 13.0f;
constexpr float titleSp = 18.0f;
constexpr float textSp = 14.0f;
/// The stand-in icon's side against the picture's.
constexpr float iconShare = 0.6f;
constexpr std::size_t textLines = 2;

} // namespace

void NoticePainter::paint(Canvas& canvas, const Notice& notice, Point size, float dp,
                          const gpu2d::ui::Insets& safe, const PanelLook& look) const {
    const float unit = dp * look.scale;
    const float margin = marginDp * dp;
    const float padding = paddingDp * unit;
    const float picture = pictureDp * unit;
    const float width = std::min(widthDp * unit, size.x - safe.left - safe.right - margin * 2.0f);
    const float inset = padding + picture + gapDp * unit;
    const float room = width - inset - padding;
    const float head = headSp * unit;
    const float title = titleSp * unit;
    const float text = textSp * unit;
    std::vector<std::string> lines = gpu2d::ui::wrapped(text_, notice.text, room, text);
    if (lines.size() > textLines) {
        // What is left goes in the last line, which is cut.
        for (std::size_t i = textLines; i < lines.size(); ++i) {
            lines[textLines - 1] += " " + lines[i];
        }
        lines.resize(textLines);
        lines.back() = gpu2d::ui::fitted(text_, lines.back(), room, text);
    }
    const float tall = text_.lineHeight(head) + text_.lineHeight(title) +
                       text_.lineHeight(text) * static_cast<float>(lines.size());
    const float height = std::max(picture, tall) + padding * 2.0f;
    const Rect card{size.x - safe.right - margin - width, size.y - safe.bottom - margin - height,
                    width, height};

    // Solid, as the volume display, so a busy game behind never muddies it.
    const RoundRect shape{card, cornerDp * unit};
    fillRoundRect(canvas, shape, [fill = withAlpha(inks_.panel, look.alpha)](Point, float) {
        return fill;
    });
    fillBand(canvas, shape, shape.grown(-1.5f * dp),
             [rim = withAlpha(inks_.rim, look.alpha)](Point, float) {
                 return rim;
             });
    paintPicture(
        canvas, notice,
        RoundRect{Rect{card.x + padding, card.centreY() - picture * 0.5f, picture, picture},
                  pictureCornerDp * unit},
        look.alpha);

    const float left = card.x + inset;
    float top = card.centreY() - tall * 0.5f;
    text_.draw(canvas, notice.heading, Point{left, top}, head, withAlpha(inks_.accent, look.alpha));
    top += text_.lineHeight(head);
    text_.draw(canvas, gpu2d::ui::fitted(text_, notice.title, room, title), Point{left, top}, title,
               withAlpha(inks_.ink, look.alpha));
    top += text_.lineHeight(title);
    for (const std::string& line : lines) {
        text_.draw(canvas, line, Point{left, top}, text, withAlpha(inks_.inkSoft, look.alpha));
        top += text_.lineHeight(text);
    }
}

void NoticePainter::paintPicture(Canvas& canvas, const Notice& notice, const RoundRect& shape,
                                 float alpha) const {
    if (const gpu2d::Texture* texture = images_.find(notice.picture)) {
        drawTextureRound(canvas, shape, texture->view(),
                         coverSource(static_cast<float>(texture->width()),
                                     static_cast<float>(texture->height()), shape.rect),
                         withAlpha(white, alpha));
        return;
    }
    fillRoundRect(canvas, shape, [fill = withAlpha(inks_.sunk, alpha)](Point, float) {
        return fill;
    });
    const float side = shape.rect.width * iconShare;
    if (const gpu2d::Texture* icon =
            images_.icon(notice.icon, static_cast<int>(std::lround(side)))) {
        canvas.image(icon->view(),
                     gpu2d::Rect{0.0f, 0.0f, static_cast<float>(icon->width()),
                                 static_cast<float>(icon->height())},
                     gpu2d::Rect{shape.rect.centreX() - side * 0.5f,
                                 shape.rect.centreY() - side * 0.5f, side, side},
                     withAlpha(inks_.accent, alpha));
    }
}

} // namespace opensu::ui
