// mapping_page_painter — draws the button mapping editor in the context menu's look: a card in
// the theme's colours over the dimmed screen with the title and note on top, the pad's faint
// drawing (`padDrawing`) with a chip per pad button and what it sends beside it (dim when it sends
// itself, in the accent when changed), the strip of chords and settings under it, the focused
// button's bindings panel right of them, the picker popover of tiles in its tabs with the scroll
// bar beside them, the listening prompt over the dimmed board, and the button hints along the foot.
// The card's buttons draw as the pad's glyphs whatever device was used last; only the hints follow
// it.
#pragma once

#include <span>
#include <string>

#include "button_glyph.hpp"
#include "gpu2d/ui/typesetter.hpp"
#include "mapping_page.hpp"
#include "panel_fade.hpp"
#include "vector_icon.hpp"

#include "panel_inks.hpp"

namespace opensu::ui {

class MappingPagePainter {
  public:
    MappingPagePainter(const input::Prompts& prompts, gpu2d::ui::Typesetter& text,
                       IconAtlas& icons) noexcept
        : text_{text}, icons_{icons}, glyphs_{prompts, text}, padGlyphs_{prompts, text, true} {
    }

    /// Draws in `palette`'s colours from now on; the default palette's until set.
    void setPalette(const theme::Palette& palette) noexcept {
        inks_ = panelInksOf(palette);
    }
    /// Draws `page` into a frame of `size` at `dp` pixels per dp, as faded and scaled by `look`.
    void paint(Canvas& canvas, const MappingPage& page, Point size, float dp,
               const PanelLook& look) const;

  private:
    /// The silhouette, each pad button's chip and its callout.
    void paintBoard(Canvas& canvas, const MappingPage& page, const MappingLayout& layout,
                    float alpha) const;
    /// What `item` sends, beside its chip on `slot`'s side; returns where it was drawn.
    Rect paintCallout(Canvas& canvas, const MappingItem& item, const MappingSlot& slot, float unit,
                      float alpha) const;
    /// The chords, Add chord, Steam Input and Reset under the board.
    void paintStrip(Canvas& canvas, const MappingPage& page, const MappingLayout& layout,
                    float alpha) const;
    void paintStripChip(Canvas& canvas, const MappingItem& item, const Rect& chip, float unit,
                        float alpha) const;
    /// `item`'s button or chord, an arrow and what it sends, from `x` on `centreY` up to `right`.
    void paintBinding(Canvas& canvas, const MappingItem& item, float x, float centreY, float right,
                      float unit, float alpha) const;
    /// The focused button's bindings, its rows scrolled to the focused one.
    void paintPanel(Canvas& canvas, const MappingPage& page, const MappingPanel& panel, float unit,
                    float alpha) const;
    /// A panel row's button in `box`, `mark` on it `sp` large.
    void paintRowButton(Canvas& canvas, const Rect& box, std::string_view mark, float sp,
                        float unit, float alpha) const;
    /// The picker beside the focused chip.
    void paintPopover(Canvas& canvas, const MappingPage& page, const MappingPopover& popover,
                      float unit, float alpha) const;
    /// The picker's tabs down its left side, the one shown marked.
    /// The level tabs beside the title, the one edited filled.
    void paintTabs(Canvas& canvas, const MappingPage& page, const MappingPopover& popover,
                   float unit, float alpha) const;
    /// The board dimmed under the prompt to hold a chord.
    void paintListening(Canvas& canvas, const MappingPage& page, const MappingLayout& layout,
                        float alpha) const;
    /// The button prompts along the foot of the card.
    void paintHints(Canvas& canvas, const MappingPage& page, const MappingLayout& layout,
                    float alpha) const;

    /// How wide `keys` draw in a row at glyph size `box`.
    [[nodiscard]] float glyphRunWidth(std::span<const std::string> keys, float box) const;
    /// Draws `keys` in a row from `x`, centred on `centreY`; returns where the row ends.
    float paintGlyphRun(Canvas& canvas, std::span<const std::string> keys, float x, float centreY,
                        float box, Colour ink) const;

    gpu2d::ui::Typesetter& text_;
    IconAtlas& icons_;
    /// The hints', as the device last used.
    ButtonGlyphPainter glyphs_;
    /// The card's pad buttons, always the pad's: what the layout sizes chips and tiles for.
    ButtonGlyphPainter padGlyphs_;
    PanelInks inks_{panelInksOf(theme::Palette{})};
};

} // namespace opensu::ui
