#include "unlock_notice_painter.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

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
constexpr std::string_view heading = "Achievement unlocked";

} // namespace

void UnlockNoticePainter::paint(Canvas& canvas, const Unlock& unlock, Point size, float dp,
                                const gpu2d::ui::Insets& safe, const PanelLook& look) const {
    const float unit = dp * look.scale;
    const float margin = marginDp * dp;
    const float padding = paddingDp * unit;
    const float picture = pictureDp * unit;
    const float width = std::min(widthDp * unit, size.x - safe.left - safe.right - margin * 2.0f);
    const float height = picture + padding * 2.0f;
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
    paintPicture(canvas, unlock,
                 RoundRect{Rect{card.x + padding, card.y + padding, picture, picture},
                           pictureCornerDp * unit},
                 look.alpha);

    const float left = card.x + padding + picture + gapDp * unit;
    const float room = card.right() - padding - left;
    const float head = headSp * unit;
    const float title = titleSp * unit;
    const float text = textSp * unit;
    const bool told = !unlock.text.empty();
    const float tall =
        text_.lineHeight(head) + text_.lineHeight(title) + (told ? text_.lineHeight(text) : 0.0f);
    float top = card.centreY() - tall * 0.5f;
    text_.draw(canvas, heading, Point{left, top}, head, withAlpha(inks_.accent, look.alpha));
    top += text_.lineHeight(head);
    text_.draw(canvas, gpu2d::ui::fitted(text_, unlock.title, room, title), Point{left, top}, title,
               withAlpha(inks_.ink, look.alpha));
    if (told) {
        top += text_.lineHeight(title);
        text_.draw(canvas, gpu2d::ui::fitted(text_, unlock.text, room, text), Point{left, top},
                   text, withAlpha(inks_.inkSoft, look.alpha));
    }
}

void UnlockNoticePainter::paintPicture(Canvas& canvas, const Unlock& unlock, const RoundRect& shape,
                                       float alpha) const {
    if (const gpu2d::Texture* texture = images_.find(unlock.picture)) {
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
            images_.icon(Icon::FolderTrophy, static_cast<int>(std::lround(side)))) {
        canvas.image(icon->view(),
                     gpu2d::Rect{0.0f, 0.0f, static_cast<float>(icon->width()),
                                 static_cast<float>(icon->height())},
                     gpu2d::Rect{shape.rect.centreX() - side * 0.5f,
                                 shape.rect.centreY() - side * 0.5f, side, side},
                     withAlpha(inks_.accent, alpha));
    }
}

} // namespace opensu::ui
