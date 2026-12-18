#include "mapping_page_painter.hpp"

#include <algorithm>
#include <array>
#include <string>

#include "gpu2d/ui/scroll_bar.hpp"
#include "gpu2d/ui/text_fit.hpp"
#include "hint_row.hpp"
#include "hud.hpp"
#include "paint.hpp"
#include "round_shape.hpp"

namespace opensu::ui {
namespace {

constexpr Colour scrim{0, 0, 0, 115};
constexpr Colour cardFill{0xF8, 0xF8, 0xFB, 255};
constexpr Colour chipFill{0xFF, 0xFF, 0xFF, 255};
constexpr Colour outlineInk = palette::control;
constexpr Colour accent{0x5B, 0x4F, 0x9A, 255};
constexpr Colour accentWash{0xE7, 0xE4, 0xF4, 255};
constexpr Colour tileFill{0xF1, 0xF0, 0xF5, 255};
constexpr Colour shadow{0, 0, 0, 50};
constexpr float silhouetteShade = 0.05f;
constexpr float listeningVeil = 0.8f;
constexpr float titleSp = 19.0f;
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

constexpr float tabSp = 14.0f;
constexpr float tabInsetDp = 16.0f;
constexpr float tabBarDp = 4.0f;
constexpr float tabBarInsetDp = 5.0f;

constexpr std::array<HintPrompt, 2> boardHints{{{"A", "Change"}, {"B", "Close"}}};
constexpr std::array<HintPrompt, 4> levelledBoardHints{
    {{"LB", ""}, {"RB", "Level"}, {"A", "Change"}, {"B", "Close"}}};
constexpr std::array<HintPrompt, 2> bindingsHints{{{"A", "Bindings"}, {"B", "Close"}}};
constexpr std::array<HintPrompt, 4> levelledBindingsHints{
    {{"LB", ""}, {"RB", "Level"}, {"A", "Bindings"}, {"B", "Close"}}};
constexpr std::array<HintPrompt, 2> panelHints{{{"A", "Change"}, {"B", "Back"}}};
constexpr std::array<HintPrompt, 4> levelledPanelHints{
    {{"LB", ""}, {"RB", "Level"}, {"A", "Change"}, {"B", "Back"}}};
constexpr std::array<HintPrompt, 2> pickHints{{{"A", "Choose"}, {"B", "Back"}}};
constexpr std::array<HintPrompt, 4> tabbedPickHints{
    {{"LB", ""}, {"RB", "Tab"}, {"A", "Choose"}, {"B", "Back"}}};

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
void paintFocus(Canvas& canvas, const RoundRect& box, float unit, float alpha) {
    fillBand(canvas, box, box.grown(-outlineDp * unit), [alpha](Point, float) {
        return withAlpha(outlineInk, alpha);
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
    fillShape(canvas, RoundRect{layout.card, layout.radius}, cardFill, look.alpha);

    const float unit = layout.unit;
    const float title = titleSp * unit;
    text_.drawCentred(canvas, gpu2d::ui::fitted(text_, page.title(), layout.title.width, title),
                      Point{layout.title.x, layout.title.centreY()}, title,
                      withAlpha(palette::ink, look.alpha));
    const float note = noteSp * unit;
    paintLevels(canvas, page, layout, look.alpha);
    text_.drawCentred(canvas, gpu2d::ui::fitted(text_, page.noteShown(), layout.note.width, note),
                      Point{layout.note.x, layout.note.centreY()}, note,
                      withAlpha(palette::inkSoft, look.alpha));

    paintBoard(canvas, page, layout, look.alpha);
    paintStrip(canvas, page, layout, look.alpha);
    if (layout.panel) {
        paintPanel(canvas, page, *layout.panel, unit, look.alpha);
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
    const MappingSilhouette& body = layout.silhouette;
    // Opaque, so the grips and the body do not darken where they overlap.
    const Colour shade = mix(cardFill, palette::ink, silhouetteShade);
    fillShape(canvas, RoundRect{body.leftGrip, body.gripRadius}, shade, alpha);
    fillShape(canvas, RoundRect{body.rightGrip, body.gripRadius}, shade, alpha);
    fillShape(canvas, RoundRect{body.body, body.bodyRadius}, shade, alpha);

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
        fillShape(canvas, chip, chipFill, alpha);
        paintGlyphRun(canvas, item.glyphs,
                      slot.chip.centreX() - glyphRunWidth(item.glyphs, glyph) * 0.5f,
                      slot.chip.centreY(), glyph, withAlpha(outlineInk, alpha));
        const Rect callout = paintCallout(canvas, item, slot, unit, alpha);
        if (focused && board) {
            // One ring round the chip and what it sends.
            const float pad = calloutPadDp * unit;
            const Rect ring = RoundRect{slot.chip, 0.0f}.grown(pad).rect.united(
                RoundRect{callout, 0.0f}.grown(pad).rect);
            paintFocus(canvas, RoundRect{ring, chip.radius + pad}, unit, alpha);
        } else if (focused) {
            paintFocus(canvas, chip, unit, alpha);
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
    const Colour ink = item.own       ? withAlpha(accent, alpha)
                       : item.changed ? withAlpha(palette::ink, alpha)
                                      : withAlpha(palette::inkSoft, alpha * 0.75f);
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
                paintFocus(canvas, RoundRect{slot.chip, stripRadiusDp * unit}, unit, alpha);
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
            paintFocus(canvas, RoundRect{slot.chip, stripRadiusDp * unit}, unit, alpha);
        }
    }
}

void MappingPagePainter::paintStripChip(Canvas& canvas, const MappingItem& item, const Rect& chip,
                                        float unit, float alpha) const {
    fillShape(canvas, RoundRect{chip, stripRadiusDp * unit}, chipFill, alpha);
    const float size = stripSp * unit;
    const float inset = stripInsetDp * unit;
    const float centreY = chip.centreY();
    const Colour ink = withAlpha(palette::ink, alpha);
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
                          withAlpha(palette::inkSoft, alpha));
        return;
    }
    paintBinding(canvas, item, chip.x + inset, centreY, chip.right() - inset, unit, alpha);
}

void MappingPagePainter::paintBinding(Canvas& canvas, const MappingItem& item, float x,
                                      float centreY, float right, float unit, float alpha) const {
    const float size = stripSp * unit;
    const float glyph = glyphDp * unit;
    const Colour ink = withAlpha(palette::ink, alpha);
    x = paintGlyphRun(canvas,
                      std::span{item.glyphs}.first(std::min<std::size_t>(item.glyphs.size(), 1)), x,
                      centreY, glyph, ink);
    if (item.glyphs.size() > 1) {
        text_.drawCentred(canvas, " + ", Point{x, centreY}, size,
                          withAlpha(palette::inkSoft, alpha));
        x += text_.measure(" + ", size);
        x = paintGlyphRun(canvas, std::span{item.glyphs}.subspan(1), x, centreY, glyph, ink);
    }
    x += arrowGapDp * unit;
    paintArrow(canvas, x, centreY, arrowDp * unit, unit, withAlpha(palette::inkSoft, alpha));
    x += (arrowDp + arrowGapDp) * unit;
    const Colour sends = withAlpha(item.own ? accent : palette::ink, alpha);
    if (item.changed && !item.valueGlyphs.empty()) {
        paintGlyphRun(canvas, item.valueGlyphs, x, centreY, glyph * 0.9f, sends);
    } else {
        text_.drawCentred(canvas, gpu2d::ui::fitted(text_, item.value, right - x, size),
                          Point{x, centreY}, size, sends);
    }
}

void MappingPagePainter::paintPanel(Canvas& canvas, const MappingPage& page,
                                    const MappingPanel& panel, float unit, float alpha) const {
    fillShape(canvas, RoundRect{panel.box, popoverRadiusDp * unit}, tileFill, alpha);
    const float header = headerSp * unit;
    const float small = noteSp * unit;
    const MappingItem* button = page.focused();
    const std::vector<std::size_t> rows = page.panelRows();
    if (rows.empty() || button == nullptr) {
        text_.drawCentred(
            canvas,
            gpu2d::ui::fitted(text_, "A button's bindings show here", panel.header.width, small),
            Point{panel.header.x, panel.header.centreY()}, small,
            withAlpha(palette::inkSoft, alpha));
        return;
    }
    const float x = paintGlyphRun(canvas, button->glyphs, panel.header.x, panel.header.centreY(),
                                  glyphDp * unit, withAlpha(outlineInk, alpha)) +
                    glyphGapDp * 2.0f * unit;
    text_.drawCentred(canvas,
                      gpu2d::ui::fitted(text_, button->label, panel.header.right() - x, header),
                      Point{x, panel.header.centreY()}, header, withAlpha(palette::ink, alpha));

    const ScopedClip clip{canvas, panel.body};
    const float inset = rowInsetDp * unit;
    for (std::size_t i = 0; i < rows.size() && i < panel.rows.size(); ++i) {
        const Rect& row = panel.rows[i];
        const RoundRect shape{row, tileRadiusDp * unit};
        fillShape(canvas, shape, chipFill, alpha);
        if (rows[i] == panelChordRow) {
            text_.drawCentred(canvas, "+ Chord", Point{row.x + inset, row.centreY()},
                              stripSp * unit, withAlpha(palette::ink, alpha));
        } else {
            const MappingItem& item = page.items()[rows[i]];
            paintBinding(canvas, item, row.x + inset, row.y + row.height * rowLineDp,
                         row.right() - inset, unit, alpha);
            text_.drawCentred(
                canvas, gpu2d::ui::fitted(text_, item.origin, row.width - 2.0f * inset, small),
                Point{row.x + inset, row.y + row.height * (1.0f - rowLineDp)}, small,
                withAlpha(item.own ? accent : palette::inkSoft, alpha));
        }
        if (page.mode() == MappingMode::Panel && i == page.panelFocus()) {
            paintFocus(canvas, shape, unit, alpha);
        }
    }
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
    fillShape(canvas, box, chipFill, alpha);
    fillBand(canvas, box, box.grown(-1.0f * unit), [alpha](Point, float) {
        return withAlpha(palette::off, alpha);
    });

    // The header: what is being changed, and an arrow to the tiles.
    const MappingPick& pick = page.picker();
    const Colour ink = withAlpha(palette::ink, alpha);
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
                                  withAlpha(palette::inkSoft, alpha));
                x += text_.measure(" + ", heading);
            }
            x = paintGlyphRun(canvas, std::span{pick.glyphs}.subspan(i, 1), x, centreY, glyph, ink);
        }
        if (!pick.label.empty()) {
            const std::string named = "  " + pick.label;
            text_.drawCentred(canvas, named, Point{x, centreY}, heading,
                              withAlpha(palette::inkSoft, alpha));
        }
    }

    paintTabs(canvas, page, popover, unit, alpha);
    // The toolkit's scroll thumb, in the card's ink: there are more tiles below or above.
    const gpu2d::Rect thumb = gpu2d::ui::scrollThumb(onCanvas(popover.track), popover.scroll,
                                                     gpu2d::ui::scrollBarMinDp * unit);
    if (thumb.width > 0.0f && thumb.height > 0.0f) {
        canvas.fillRoundRect(thumb, thumb.width * 0.5f, withAlpha(outlineInk, alpha * 0.6f));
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
        fillShape(canvas, shape, current ? accentWash : tileFill, alpha);
        const Colour tint = withAlpha(current ? accent : outlineInk, alpha);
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
            paintFocus(canvas, shape, unit, alpha);
        }
    }
}

void MappingPagePainter::paintLevels(Canvas& canvas, const MappingPage& page,
                                     const MappingLayout& layout, float alpha) const {
    const float unit = layout.unit;
    const float size = tabSp * unit;
    for (std::size_t i = 0; i < layout.levels.size() && i < page.levels().size(); ++i) {
        const Rect& box = layout.levels[i];
        const bool edited = i == page.level();
        fillShape(canvas, RoundRect{box, box.height * 0.5f}, edited ? accent : tileFill, alpha);
        const std::string words =
            gpu2d::ui::fitted(text_, page.levels()[i], box.width - tabInsetDp * unit, size);
        text_.drawCentred(canvas, words,
                          Point{box.centreX() - text_.measure(words, size) * 0.5f, box.centreY()},
                          size, withAlpha(edited ? chipFill : palette::inkSoft, alpha));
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
        fillShape(canvas, shape, chosen ? accentWash : tileFill, alpha);
        if (chosen) {
            const float bar = tabBarDp * unit;
            const float height = box.height * 0.4f;
            fillShape(canvas,
                      RoundRect{Rect{box.x + tabBarInsetDp * unit, box.centreY() - height * 0.5f,
                                     bar, height},
                                bar * 0.5f},
                      accent, alpha);
        }
        const std::string words =
            gpu2d::ui::fitted(text_, pick.tabs[i], box.width - 1.5f * inset, size);
        text_.drawCentred(canvas, words, Point{box.x + inset, box.centreY()}, size,
                          withAlpha(chosen ? palette::ink : palette::inkSoft, alpha));
    }
}

void MappingPagePainter::paintListening(Canvas& canvas, const MappingPage& page,
                                        const MappingLayout& layout, float alpha) const {
    const float unit = layout.unit;
    const Rect dimmed{layout.board.x, layout.board.y, layout.board.width,
                      layout.chordWindow.bottom() - layout.board.y};
    canvas.fillRect(onCanvas(dimmed), withAlpha(cardFill, alpha * listeningVeil));

    const float size = promptSp * unit;
    const float hint = noteSp * unit;
    const float glyph = glyphDp * 0.85f * unit;
    const std::array<std::string, 1> cancelKey{"B"};
    const std::string cancels = " cancels";
    const float hintWidth = glyphRunWidth(cancelKey, glyph) + text_.measure(cancels, hint);
    const float pad = promptPadDp * unit;
    const float width = std::max(text_.measure(page.prompt(), size), hintWidth) + 2.0f * pad;
    const float height = 2.0f * promptLineDp * unit + pad;
    const Rect panel{dimmed.centreX() - width * 0.5f, dimmed.centreY() - height * 0.5f, width,
                     height};
    const RoundRect shape{panel, popoverRadiusDp * unit};
    fillShape(canvas, shape, chipFill, alpha);
    fillBand(canvas, shape, shape.grown(-1.0f * unit), [alpha](Point, float) {
        return withAlpha(palette::off, alpha);
    });
    const float first = panel.y + pad * 0.5f + promptLineDp * unit * 0.5f;
    text_.drawCentred(canvas, page.prompt(),
                      Point{panel.centreX() - text_.measure(page.prompt(), size) * 0.5f, first},
                      size, withAlpha(palette::ink, alpha));
    const float second = first + promptLineDp * unit;
    const float x = paintGlyphRun(canvas, cancelKey, panel.centreX() - hintWidth * 0.5f, second,
                                  glyph, withAlpha(outlineInk, alpha));
    text_.drawCentred(canvas, cancels, Point{x, second}, hint, withAlpha(palette::inkSoft, alpha));
}

void MappingPagePainter::paintHints(Canvas& canvas, const MappingPage& page,
                                    const MappingLayout& layout, float alpha) const {
    if (page.mode() == MappingMode::Listening) {
        return;
    }
    const bool levelled = page.levels().size() > 1;
    std::span<const HintPrompt> hints = levelled ? std::span<const HintPrompt>{levelledBoardHints}
                                                 : std::span<const HintPrompt>{boardHints};
    if (page.mode() == MappingMode::Panel) {
        hints = levelled ? std::span<const HintPrompt>{levelledPanelHints}
                         : std::span<const HintPrompt>{panelHints};
    } else if (!page.panelRows().empty()) {
        hints = levelled ? std::span<const HintPrompt>{levelledBindingsHints}
                         : std::span<const HintPrompt>{bindingsHints};
    }
    if (page.mode() == MappingMode::Picking) {
        hints = page.picker().tabs.size() > 1 ? std::span<const HintPrompt>{tabbedPickHints}
                                              : std::span<const HintPrompt>{pickHints};
    }
    paintHintRow(canvas, glyphs_, text_, hints,
                 Point{layout.card.centreX(), layout.hints.centreY()}, layout.unit,
                 withAlpha(outlineInk, alpha));
}

} // namespace opensu::ui
