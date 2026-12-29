#include "mapping_page_painter.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "gpu2d/ui/scroll_bar.hpp"
#include "gpu2d/ui/text_fit.hpp"
#include "hint_row.hpp"
#include "hud.hpp"
#include "paint.hpp"
#include "round_shape.hpp"

namespace opensu::ui {
namespace {

constexpr Colour scrim{0, 0, 0, 115};
constexpr Colour shadow{0, 0, 0, 50};
constexpr float silhouetteShade = 0.12f;
constexpr float listeningVeil = 0.8f;
constexpr float titleSp = 19.0f;
/// The × of a panel row, an x-height glyph.
constexpr float removeSp = 24.0f;
constexpr float noteSp = 13.0f;
constexpr float calloutSp = 14.0f;
constexpr float stripSp = 14.0f;
constexpr float headerSp = 15.0f;
constexpr float tileSp = 14.0f;
constexpr float promptSp = 18.0f;
constexpr float chipRadiusDp = 10.0f;
constexpr float stripRadiusDp = 12.0f;
constexpr float popoverRadiusDp = 14.0f;
constexpr float tileRadiusDp = 9.0f;
constexpr float outlineDp = 1.8f;
constexpr float glyphDp = 22.0f;
constexpr float glyphGapDp = 4.0f;
constexpr float stripInsetDp = 14.0f;
constexpr float calloutPadDp = 6.0f;
constexpr float arrowDp = 18.0f;
constexpr float arrowGapDp = 8.0f;
constexpr float promptPadDp = 22.0f;
constexpr float promptLineDp = 30.0f;
constexpr float rowInsetDp = 12.0f;
constexpr float rowLineDp = 0.3f;
constexpr float rowButtonInsetDp = 4.0f;

constexpr float tabSp = 14.0f;
constexpr float tabInsetDp = 16.0f;
constexpr float tabBarDp = 4.0f;
constexpr float tabBarInsetDp = 5.0f;

constexpr std::array<HintPrompt, 2> boardHints{{{"A", "Change"}, {"B", "Close"}}};
constexpr std::array<HintPrompt, 2> bindingsHints{{{"A", "Bindings"}, {"B", "Close"}}};
constexpr std::array<HintPrompt, 2> pickHints{{{"A", "Choose"}, {"B", "Back"}}};
constexpr std::array<HintPrompt, 4> tabbedPickHints{
    {{"LB", ""}, {"RB", "Tab"}, {"A", "Choose"}, {"B", "Back"}}};
constexpr std::array<HintPrompt, 3> remotePickHints{
    {{"A", "Choose"}, {"A", "Hold for next tab"}, {"B", "Back"}}};

/// A right-pointing arrow from `x`, `length` long, centred on `centreY`.
void paintArrow(Canvas& canvas, float x, float centreY, float length, float unit, Colour ink) {
    const float width = 1.8f * unit;
    const float head = length * 0.35f;
    const Point tip{x + length, centreY};
    canvas.line(Point{x, centreY}, tip, width, ink);
    canvas.line(Point{tip.x - head, centreY - head}, tip, width, ink);
    canvas.line(Point{tip.x - head, centreY + head}, tip, width, ink);
}

/// The outline drawn round a focused box.
void paintFocus(Canvas& canvas, const RoundRect& box, float unit, Colour outline) {
    fillBand(canvas, box, box.grown(-outlineDp * unit), [outline](Point, float) {
        return outline;
    });
}

void fillShape(Canvas& canvas, const RoundRect& shape, Colour colour, float alpha) {
    fillRoundRect(canvas, shape, [colour, alpha](Point, float) {
        return withAlpha(colour, alpha);
    });
}

} // namespace

float MappingPagePainter::glyphRunWidth(std::span<const std::string> keys, float box) const {
    float width = 0.0f;
    for (const std::string& key : keys) {
        width += padGlyphs_.advance(key, box);
    }
    return width +
           static_cast<float>(keys.empty() ? 0 : keys.size() - 1) * glyphGapDp / glyphDp * box;
}

float MappingPagePainter::paintGlyphRun(Canvas& canvas, std::span<const std::string> keys, float x,
                                        float centreY, float box, Colour ink) const {
    for (const std::string& key : keys) {
        const float advance = padGlyphs_.advance(key, box);
        padGlyphs_.paint(canvas, key, Point{x + advance * 0.5f, centreY}, box, ink);
        x += advance + glyphGapDp / glyphDp * box;
    }
    return x - (keys.empty() ? 0.0f : glyphGapDp / glyphDp * box);
}

void MappingPagePainter::paint(Canvas& canvas, const MappingPage& page, Point size, float dp,
                               const PanelLook& look) const {
    if (look.alpha <= 0.0f) {
        return;
    }
    const MappingLayout layout = page.layout(Rect{0.0f, 0.0f, size.x, size.y}, dp);
    // One backdrop, under the topmost modal: the card, or a modal picker over it.
    const bool modalPicker = layout.popover && layout.popover->modal;
    const gpu2d::Rect screen{0.0f, 0.0f, size.x, size.y};
    if (!modalPicker) {
        canvas.fillRect(screen, withAlpha(scrim, look.alpha));
    }
    const PanelScope scope{canvas, Point{layout.card.centreX(), layout.card.centreY()}, look.scale};
    fillShape(canvas, RoundRect{layout.card, layout.radius}, inks_.panel, look.alpha);

    const float unit = layout.unit;
    const float title = titleSp * layout.words;
    text_.drawCentred(canvas, gpu2d::ui::fitted(text_, page.title(), layout.title.width, title),
                      Point{layout.title.x, layout.title.centreY()}, title,
                      withAlpha(inks_.ink, look.alpha));
    const float note = noteSp * layout.words;
    text_.drawCentred(canvas, gpu2d::ui::fitted(text_, page.noteShown(), layout.note.width, note),
                      Point{layout.note.x, layout.note.centreY()}, note,
                      withAlpha(inks_.inkSoft, look.alpha));

    paintBoard(canvas, page, layout, look.alpha);
    paintStrip(canvas, page, layout, look.alpha);
    if (layout.panel) {
        paintPanel(canvas, page, *layout.panel, layout.words, look.alpha);
    }
    if (page.mode() == MappingMode::Listening) {
        paintListening(canvas, page, layout, look.alpha);
    }
    if (modalPicker) {
        canvas.fillRect(screen, withAlpha(scrim, look.alpha));
    }
    if (layout.popover) {
        paintPopover(canvas, page, *layout.popover, unit, look.alpha);
    }
    paintHints(canvas, page, layout, look.alpha);
}

void MappingPagePainter::paintBoard(Canvas& canvas, const MappingPage& page,
                                    const MappingLayout& layout, float alpha) const {
    const float unit = layout.unit;
    const auto pixels = static_cast<int>(std::lround(layout.drawing.width));
    if (const gpu2d::Texture* drawing = icons_.mask(padDrawing(page.pad()), pixels)) {
        canvas.image(drawing->view(), wholeOf(*drawing),
                     gpu2d::Rect{layout.drawing.x, layout.drawing.y, layout.drawing.width,
                                 layout.drawing.height},
                     withAlpha(inks_.ink, alpha * silhouetteShade));
    }

    const bool board = page.mode() == MappingMode::Board;
    const float glyph = glyphDp * unit;
    for (std::size_t i = 0; i < page.items().size(); ++i) {
        const MappingSlot& slot = layout.slots[i];
        if (slot.side == CalloutSide::Inside) {
            continue;
        }
        const MappingItem& item = page.items()[i];
        const bool focused = i == page.focus() && page.mode() != MappingMode::Listening;
        const RoundRect chip{slot.chip, chipRadiusDp * unit};
        fillShape(canvas, chip, inks_.raised, alpha);
        paintGlyphRun(canvas, item.glyphs,
                      slot.chip.centreX() - glyphRunWidth(item.glyphs, glyph) * 0.5f,
                      slot.chip.centreY(), glyph, withAlpha(inks_.accent, alpha));
        const Rect callout = paintCallout(canvas, item, slot, unit, alpha);
        if (focused && board) {
            // One ring round the chip and what it sends.
            const float pad = calloutPadDp * unit;
            const Rect ring = RoundRect{slot.chip, 0.0f}.grown(pad).rect.united(
                RoundRect{callout, 0.0f}.grown(pad).rect);
            paintFocus(canvas, RoundRect{ring, chip.radius + pad}, unit,
                       withAlpha(inks_.accent, alpha));
        } else if (focused) {
            paintFocus(canvas, chip, unit, withAlpha(inks_.accent, alpha));
        }
    }
}

Rect MappingPagePainter::paintCallout(Canvas& canvas, const MappingItem& item,
                                      const MappingSlot& slot, float unit, float alpha) const {
    const float size = calloutSp * unit;
    const float glyph = glyphDp * 0.9f * unit;
    const bool showGlyphs = item.changed && !item.valueGlyphs.empty();
    const std::string words =
        showGlyphs ? std::string{} : gpu2d::ui::fitted(text_, item.value, slot.callout.width, size);
    const float width =
        showGlyphs ? glyphRunWidth(item.valueGlyphs, glyph) : text_.measure(words, size);
    float x = slot.callout.x;
    if (slot.side == CalloutSide::Left) {
        x = slot.callout.right() - width;
    } else if (slot.side == CalloutSide::Above || slot.side == CalloutSide::Below) {
        x = slot.callout.centreX() - width * 0.5f;
    }
    const float centreY = slot.callout.centreY();
    // The accent for what the level edited sets, ink for what it inherits, dim for a button
    // sending itself.
    const Colour ink = item.own       ? withAlpha(inks_.accent, alpha)
                       : item.changed ? withAlpha(inks_.ink, alpha)
                                      : withAlpha(inks_.inkSoft, alpha * 0.75f);
    if (showGlyphs) {
        paintGlyphRun(canvas, item.valueGlyphs, x, centreY, glyph, ink);
    } else {
        text_.drawCentred(canvas, words, Point{x, centreY}, size, ink);
    }
    return Rect{x, slot.callout.y, width, slot.callout.height};
}

void MappingPagePainter::paintStrip(Canvas& canvas, const MappingPage& page,
                                    const MappingLayout& layout, float alpha) const {
    const float unit = layout.unit;
    for (std::size_t i = 0; i < page.items().size(); ++i) {
        const MappingSlot& slot = layout.slots[i];
        if (slot.side != CalloutSide::Inside) {
            continue;
        }
        const MappingItem& item = page.items()[i];
        const bool focused = i == page.focus() && page.mode() != MappingMode::Listening;
        if (item.trailing) {
            paintStripChip(canvas, item, slot.chip, unit, alpha);
            if (focused) {
                paintFocus(canvas, RoundRect{slot.chip, stripRadiusDp * unit}, unit,
                           withAlpha(inks_.accent, alpha));
            }
            continue;
        }
        const Rect shown = slot.chip.intersected(layout.chordWindow);
        if (shown.width <= 0.0f) {
            continue;
        }
        const ScopedClip clip{canvas, layout.chordWindow};
        paintStripChip(canvas, item, slot.chip, unit, alpha);
        if (focused) {
            paintFocus(canvas, RoundRect{slot.chip, stripRadiusDp * unit}, unit,
                       withAlpha(inks_.accent, alpha));
        }
    }
}

void MappingPagePainter::paintStripChip(Canvas& canvas, const MappingItem& item, const Rect& chip,
                                        float unit, float alpha) const {
    fillShape(canvas, RoundRect{chip, stripRadiusDp * unit}, inks_.raised, alpha);
    const float size = stripSp * unit;
    const float inset = stripInsetDp * unit;
    const float centreY = chip.centreY();
    const Colour ink = withAlpha(inks_.ink, alpha);
    if (item.glyphs.empty()) {
        // Add chord, Steam Input with its setting, Reset.
        const std::string label = item.value.empty() ? item.label : item.label + " · ";
        const float room = chip.width - 2.0f * inset;
        const float labelWidth = text_.measure(label, size);
        const std::string value = gpu2d::ui::fitted(text_, item.value, room - labelWidth, size);
        const float x = chip.centreX() - (labelWidth + text_.measure(value, size)) * 0.5f;
        text_.drawCentred(canvas, gpu2d::ui::fitted(text_, label, room, size), Point{x, centreY},
                          size, ink);
        text_.drawCentred(canvas, value, Point{x + labelWidth, centreY}, size,
                          withAlpha(inks_.inkSoft, alpha));
        return;
    }
    paintBinding(canvas, item, chip.x + inset, centreY, chip.right() - inset, unit, alpha);
}

void MappingPagePainter::paintBinding(Canvas& canvas, const MappingItem& item, float x,
                                      float centreY, float right, float unit, float alpha) const {
    const float size = stripSp * unit;
    const float glyph = glyphDp * unit;
    const Colour ink = withAlpha(inks_.ink, alpha);
    x = paintGlyphRun(canvas,
                      std::span{item.glyphs}.first(std::min<std::size_t>(item.glyphs.size(), 1)), x,
                      centreY, glyph, ink);
    if (item.glyphs.size() > 1) {
        text_.drawCentred(canvas, " + ", Point{x, centreY}, size, withAlpha(inks_.inkSoft, alpha));
        x += text_.measure(" + ", size);
        x = paintGlyphRun(canvas, std::span{item.glyphs}.subspan(1), x, centreY, glyph, ink);
    }
    x += arrowGapDp * unit;
    paintArrow(canvas, x, centreY, arrowDp * unit, unit, withAlpha(inks_.inkSoft, alpha));
    x += (arrowDp + arrowGapDp) * unit;
    const Colour sends = withAlpha(item.own ? inks_.accent : inks_.ink, alpha);
    if (item.changed && !item.valueGlyphs.empty()) {
        paintGlyphRun(canvas, item.valueGlyphs, x, centreY, glyph * 0.9f, sends);
    } else {
        text_.drawCentred(canvas, gpu2d::ui::fitted(text_, item.value, right - x, size),
                          Point{x, centreY}, size, sends);
    }
}

void MappingPagePainter::paintPanel(Canvas& canvas, const MappingPage& page,
                                    const MappingPanel& panel, float unit, float alpha) const {
    fillShape(canvas, RoundRect{panel.box, popoverRadiusDp * unit}, inks_.sunk, alpha);
    const float header = headerSp * unit;
    const float small = noteSp * unit;
    const MappingItem* button = page.focused();
    const std::vector<MappingItem>& rows = page.panelRows();
    if (rows.empty() || button == nullptr) {
        text_.drawCentred(
            canvas,
            gpu2d::ui::fitted(text_, "A button's bindings show here", panel.header.width, small),
            Point{panel.header.x, panel.header.centreY()}, small, withAlpha(inks_.inkSoft, alpha));
        return;
    }
    const float x = paintGlyphRun(canvas, button->glyphs, panel.header.x, panel.header.centreY(),
                                  glyphDp * unit, withAlpha(inks_.accent, alpha)) +
                    glyphGapDp * 2.0f * unit;
    text_.drawCentred(canvas,
                      gpu2d::ui::fitted(text_, button->label, panel.header.right() - x, header),
                      Point{x, panel.header.centreY()}, header, withAlpha(inks_.ink, alpha));

    const ScopedClip clip{canvas, panel.body};
    const float inset = rowInsetDp * unit;
    for (std::size_t i = 0; i < rows.size() && i < panel.rows.size(); ++i) {
        const Rect& row = panel.rows[i];
        const MappingItem& item = rows[i];
        if (item.heading) {
            // A level's name over its rows.
            text_.drawCentred(canvas, gpu2d::ui::fitted(text_, item.label, row.width, small),
                              Point{row.x + inset * 0.5f, row.y + row.height * 0.62f}, small,
                              withAlpha(inks_.inkSoft, alpha));
            continue;
        }
        const RoundRect shape{row, tileRadiusDp * unit};
        fillShape(canvas, shape, inks_.raised, alpha);
        float right = row.right();
        for (const auto& [box, mark, sp] : {std::tuple{panel.removes[i], "\xC3\x97", removeSp},
                                            std::tuple{panel.offs[i], "Off", noteSp}}) {
            if (box.width > 0.0f) {
                right = box.x;
                paintRowButton(canvas, box, mark, sp, unit, alpha);
            }
        }
        if (item.adds && !item.glyphs.empty()) {
            const float middle = row.y + row.height * rowLineDp;
            const float end = paintGlyphRun(canvas, item.glyphs, row.x + inset, middle,
                                            glyphDp * unit, withAlpha(inks_.ink, alpha)) +
                              arrowGapDp * unit;
            text_.drawCentred(
                canvas, gpu2d::ui::fitted(text_, item.label, right - inset - end, stripSp * unit),
                Point{end, middle}, stripSp * unit, withAlpha(inks_.ink, alpha));
        } else if (item.glyphs.empty()) {
            const std::string says =
                item.value.empty() ? item.label : item.label + " · " + item.value;
            text_.drawCentred(
                canvas, gpu2d::ui::fitted(text_, says, row.width - 2.0f * inset, stripSp * unit),
                Point{row.x + inset, row.centreY()}, stripSp * unit, withAlpha(inks_.ink, alpha));
        } else {
            paintBinding(canvas, item, row.x + inset, row.y + row.height * rowLineDp, right - inset,
                         unit, alpha);
        }
        text_.drawCentred(
            canvas, gpu2d::ui::fitted(text_, item.origin, right - row.x - 2.0f * inset, small),
            Point{row.x + inset, row.y + row.height * (1.0f - rowLineDp)}, small,
            withAlpha(item.own ? inks_.accent : inks_.inkSoft, alpha));
        if (page.mode() == MappingMode::Panel && i == page.panelFocus()) {
            paintFocus(canvas, shape, unit, withAlpha(inks_.accent, alpha));
        }
    }
}

void MappingPagePainter::paintRowButton(Canvas& canvas, const Rect& box, std::string_view mark,
                                        float sp, float unit, float alpha) const {
    const RoundRect shape = RoundRect{box, tileRadiusDp * unit}.grown(-rowButtonInsetDp * unit);
    fillShape(canvas, shape, inks_.sunk, alpha);
    const float size = sp * unit;
    text_.drawCentred(canvas, mark,
                      Point{box.centreX() - text_.measure(mark, size) * 0.5f, box.centreY()}, size,
                      withAlpha(inks_.ink, alpha));
}

void MappingPagePainter::paintPopover(Canvas& canvas, const MappingPage& page,
                                      const MappingPopover& popover, float unit,
                                      float alpha) const {
    const RoundRect box{popover.box, popoverRadiusDp * unit};
    const RoundRect below{
        Rect{popover.box.x, popover.box.y + 4.0f * unit, popover.box.width, popover.box.height},
        box.radius};
    fillSoft(canvas, below.grown(2.0f * unit), 8.0f * unit, [alpha](Point, float) {
        return withAlpha(shadow, alpha);
    });
    fillShape(canvas, box, inks_.raised, alpha);
    fillBand(canvas, box, box.grown(-1.0f * unit),
             [rim = withAlpha(inks_.rim, alpha)](Point, float) {
                 return rim;
             });

    // The header: what is being changed, and an arrow to the tiles.
    const MappingPick& pick = page.picker();
    const Colour ink = withAlpha(inks_.ink, alpha);
    const float heading = headerSp * unit;
    const float glyph = glyphDp * unit;
    const float centreY = popover.header.centreY();
    float x = popover.header.x;
    if (!pick.glyphs.empty()) {
        constexpr std::string_view mappingFor = "Mapping for ";
        text_.drawCentred(canvas, mappingFor, Point{x, centreY}, heading, ink);
        x += text_.measure(mappingFor, heading);
    }
    if (pick.glyphs.empty()) {
        text_.drawCentred(canvas, pick.label, Point{x, centreY}, heading, ink);
    } else {
        for (std::size_t i = 0; i < pick.glyphs.size(); ++i) {
            if (i > 0) {
                text_.drawCentred(canvas, " + ", Point{x, centreY}, heading,
                                  withAlpha(inks_.inkSoft, alpha));
                x += text_.measure(" + ", heading);
            }
            x = paintGlyphRun(canvas, std::span{pick.glyphs}.subspan(i, 1), x, centreY, glyph, ink);
        }
        if (!pick.label.empty()) {
            const std::string named = "  " + pick.label;
            text_.drawCentred(canvas, named, Point{x, centreY}, heading,
                              withAlpha(inks_.inkSoft, alpha));
        }
    }

    paintTabs(canvas, page, popover, unit, alpha);
    // The toolkit's scroll thumb, in the card's ink: there are more tiles below or above.
    const gpu2d::Rect thumb = gpu2d::ui::scrollThumb(onCanvas(popover.track), popover.scroll,
                                                     gpu2d::ui::scrollBarMinDp * unit);
    if (thumb.width > 0.0f && thumb.height > 0.0f) {
        canvas.fillRoundRect(thumb, thumb.width * 0.5f, withAlpha(inks_.accent, alpha * 0.6f));
    }

    const ScopedClip clip{canvas, popover.body};
    const float label = tileSp * unit;
    const float inset = 10.0f * unit;
    for (std::size_t i = 0; i < pick.choices.size(); ++i) {
        const Rect& tile = popover.tiles[i];
        if (tile.width <= 0.0f || tile.intersected(popover.body).height <= 0.0f) {
            continue;
        }
        const MappingChoice& choice = pick.choices[i];
        const bool current = pick.inForce && i == pick.current;
        const RoundRect shape{tile, tileRadiusDp * unit};
        fillShape(canvas, shape, current ? inks_.chosen : inks_.sunk, alpha);
        const Colour tint = withAlpha(inks_.accent, alpha);
        if (choice.glyphs.empty()) {
            const std::string text =
                gpu2d::ui::fitted(text_, choice.label, tile.width - 2.0f * inset, label);
            text_.drawCentred(
                canvas, text,
                Point{tile.centreX() - text_.measure(text, label) * 0.5f, tile.centreY()}, label,
                tint);
        } else {
            paintGlyphRun(canvas, choice.glyphs,
                          tile.centreX() - glyphRunWidth(choice.glyphs, glyph) * 0.5f,
                          tile.centreY(), glyph, tint);
        }
        if (i == page.choice()) {
            paintFocus(canvas, shape, unit, withAlpha(inks_.accent, alpha));
        }
    }
}

void MappingPagePainter::paintTabs(Canvas& canvas, const MappingPage& page,
                                   const MappingPopover& popover, float unit, float alpha) const {
    const MappingPick& pick = page.picker();
    const float size = tabSp * unit;
    const float inset = tabInsetDp * unit;
    for (std::size_t i = 0; i < popover.tabs.size() && i < pick.tabs.size(); ++i) {
        const Rect& box = popover.tabs[i];
        const bool chosen = i == page.tab();
        // As the toolkit's side tabs: the chosen one filled, with the accent bar at its left.
        const RoundRect shape{box, tileRadiusDp * unit};
        fillShape(canvas, shape, chosen ? inks_.chosen : inks_.sunk, alpha);
        if (chosen) {
            const float bar = tabBarDp * unit;
            const float height = box.height * 0.4f;
            fillShape(canvas,
                      RoundRect{Rect{box.x + tabBarInsetDp * unit, box.centreY() - height * 0.5f,
                                     bar, height},
                                bar * 0.5f},
                      inks_.accent, alpha);
        }
        const std::string words =
            gpu2d::ui::fitted(text_, pick.tabs[i], box.width - 1.5f * inset, size);
        text_.drawCentred(canvas, words, Point{box.x + inset, box.centreY()}, size,
                          withAlpha(chosen ? inks_.ink : inks_.inkSoft, alpha));
    }
}

void MappingPagePainter::paintListening(Canvas& canvas, const MappingPage& page,
                                        const MappingLayout& layout, float alpha) const {
    const float unit = layout.unit;
    const Rect dimmed{layout.board.x, layout.board.y, layout.board.width,
                      layout.chordWindow.bottom() - layout.board.y};
    canvas.fillRect(onCanvas(dimmed), withAlpha(inks_.panel, alpha * listeningVeil));

    const float pad = promptPadDp * unit;
    // The board can be drawn small under words at the screen's own size.
    const float room = dimmed.width - 2.0f * pad;
    const float size =
        std::min(promptSp * layout.words, room / text_.measure(page.prompt(), promptSp) * promptSp);
    const float hint = noteSp * layout.words;
    const float glyph = glyphDp * 0.85f * layout.words;
    const float line = promptLineDp * layout.words;
    const std::array<std::string, 1> cancelKey{"B"};
    const std::string cancels = " cancels";
    const float hintWidth = glyphRunWidth(cancelKey, glyph) + text_.measure(cancels, hint);
    const float width = std::max(text_.measure(page.prompt(), size), hintWidth) + 2.0f * pad;
    const float height = 2.0f * line + pad;
    const Rect panel{dimmed.centreX() - width * 0.5f, dimmed.centreY() - height * 0.5f, width,
                     height};
    const RoundRect shape{panel, popoverRadiusDp * unit};
    fillShape(canvas, shape, inks_.raised, alpha);
    fillBand(canvas, shape, shape.grown(-1.0f * unit),
             [rim = withAlpha(inks_.rim, alpha)](Point, float) {
                 return rim;
             });
    const float first = panel.y + pad * 0.5f + line * 0.5f;
    text_.drawCentred(canvas, page.prompt(),
                      Point{panel.centreX() - text_.measure(page.prompt(), size) * 0.5f, first},
                      size, withAlpha(inks_.ink, alpha));
    const float second = first + line;
    const float x = paintGlyphRun(canvas, cancelKey, panel.centreX() - hintWidth * 0.5f, second,
                                  glyph, withAlpha(inks_.accent, alpha));
    text_.drawCentred(canvas, cancels, Point{x, second}, hint, withAlpha(inks_.inkSoft, alpha));
}

void MappingPagePainter::paintHints(Canvas& canvas, const MappingPage& page,
                                    const MappingLayout& layout, float alpha) const {
    if (page.mode() == MappingMode::Listening) {
        return;
    }
    std::span<const HintPrompt> hints{boardHints};
    std::vector<HintPrompt> rowHints;
    if (page.mode() == MappingMode::Panel) {
        const MappingItem* row = page.panelItem();
        rowHints.push_back({"A", row != nullptr && row->adds ? "Add" : "Change"});
        if (row != nullptr && row->removable) {
            rowHints.push_back({"X", "Remove"});
        }
        if (row != nullptr && row->turnsOff) {
            rowHints.push_back({"Y", "Off"});
        }
        rowHints.push_back({"B", "Back"});
        hints = rowHints;
    } else if (!page.panelRows().empty()) {
        hints = bindingsHints;
    }
    if (page.mode() == MappingMode::Picking) {
        if (page.picker().tabs.size() < 2) {
            hints = pickHints;
        } else if (glyphs_.remote()) {
            hints = remotePickHints;
        } else {
            hints = tabbedPickHints;
        }
    }
    paintHintRow(canvas, glyphs_, text_, hints,
                 Point{layout.card.centreX(), layout.hints.centreY()}, layout.words,
                 withAlpha(inks_.accent, alpha));
}

} // namespace opensu::ui
