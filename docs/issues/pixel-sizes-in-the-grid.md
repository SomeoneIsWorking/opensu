---
id: 562
title: Home's grid still sizes some things in raw pixels
status: resolved
symptom: gaps, padding, tile frames and the page arrows come out thin and small on a dense screen, thick on a plain one
state_items: [S005, S048]
tags: [home, layout, android]
created: 2026-12-25
updated: 2026-12-25
---

# Home's grid still sizes some things in raw pixels

Noted by the user 2026-12-25 on hearing that Channels' arrows were sized in pixels: sizes belong in dp.

Cause: limits taken over from iiSU as pixels, right only near its own 2.25 px per dp, in
`home_layout.cpp`, `tile_geometry.cpp`, `tile_painter.cpp`, `tile_motion.cpp` and `hud.cpp:paintGround`.

Fix: each is in dp and takes the frame's density (`HomeLayoutInput::dp`, `TileVisual::dp`, `FlowSpan::dp`),
so a screen with three times the pixels is laid out the same (`home_layout_test`, `tile_geometry_test`:
`denseScreen`). The least tile sizes are gone, nothing reached them. The gap follows the cell that a page's
width leaves, so a larger icon size no longer only widens the gaps. Hairlines stay one pixel at least.
