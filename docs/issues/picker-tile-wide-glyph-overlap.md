---
id: 344
title: A wide keyboard glyph runs out of its picker tile into the next
status: resolved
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

Fix: the mapping card draws its buttons as the pad's glyphs always (a pad-only
`ButtonGlyphPainter` in `MappingPagePainter`, plan 345), so every glyph is the width the layout
sizes for; only the hints follow the keyboard. Covered by the painter's design; a hidden run could not
switch to the keyboard (`/key` left the input device on the pad), so the keyboard case is for the
player to see on the device.
