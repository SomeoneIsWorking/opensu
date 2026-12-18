---
id: 344
title: A wide keyboard glyph runs out of its picker tile into the next
status: open
created: 2026-12-18
---

# A wide keyboard glyph runs out of its picker tile into the next

Reported 2026-12-18 (Fedora, from an Ally screenshot): in the Chord button picker on Global chords,
the "Shift+Tab" glyph overlaps the "Tab" tile beside it.

Observed: with keyboard prompts shown (the page driven by keys), a tile holding a wide key glyph
such as Shift+Tab draws past its right edge over the next tile. Expected: every tile is at least as
wide as what it draws.

Cause: `ui/mapping_board_layout` sizes a glyph tile from the number of glyphs (`glyphTileDp` plus
`extraGlyphDp` each), never from how wide they draw, so a key glyph wider than a pad button's
overflows. Board chips have the same fixed width.

Fix: the layout takes the glyphs' drawn widths (the painter's `ButtonGlyphPainter::advance`) to
size tiles and chips.
