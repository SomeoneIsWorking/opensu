---
id: 562
title: Home's grid still sizes some things in raw pixels
status: open
symptom: gaps, padding, tile frames and the page arrows come out thin and small on a dense screen, thick on a plain one
state_items: [S005, S048]
tags: [home, layout, android]
created: 2026-12-25
updated: 2026-12-25
---

# Home's grid still sizes some things in raw pixels

Noted by the user 2026-12-25 on hearing that Channels' arrows were sized in pixels: sizes belong in dp.

Cause: limits taken over from iiSU as pixels, right only near its own 2.25 px per dp. The arrows are done (561). Left:

- `src/ui/home_layout.cpp`: the gap between tiles (10 to 32), the padding round the page (10 to 22), the
  room under it (28 to 56) and the least tile sizes (150, 180, 196).
- `src/ui/tile_geometry.cpp:tileGeometry`: the frame's width and stroke (1.5 to 9) and least corner radii.
- `src/ui/tile_painter.cpp`: the letter of a tile without art (34 to 92).
- `src/ui/tile_motion.cpp`: the scroll's least speeds (42, 96).
- `src/ui/hud.cpp:paintGround`: the dots' least spacing (8).

Hairlines of at least one pixel are right as they are.
