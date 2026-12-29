---
id: 638
title: A tile's text changes its number of lines while the tile grows or shrinks
status: investigating
symptom: the fedora tile's "Playing Astro Bot" jumps between one and two lines during the tile's animation
state_items: []
tags: [ui, tiles, motion]
created: 2026-12-29
updated: 2026-12-29
---

# A tile's text changes its number of lines while the tile grows or shrinks

Reported 2026-12-29 on the Mac, with a picture of the fedora device tile ("Playing Astro Bot" on two lines): how many lines the text takes
depends on where the tile is in its growing or shrinking, which looks like a glitch. The lines should be settled once, and only
scale with the tile.

Cause: `TilePainter::paintBlock` broke the words again in every frame at the tile's size then. The font measures at the nearest quarter
pixel while the tile's width moves freely, so a line that just fits flips between fitting and not.

Fix (built with its test passing, not yet seen moving): `ui::settledLines` decides the lines at one fixed size from the proportion of room to letters.
