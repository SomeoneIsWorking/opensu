---
id: 426
title: A dark logo is hard to read on Showcase
status: investigating
symptom: Sky Force Reloaded's dark blue logo nearly disappears in the shade at the left of Showcase
state_items: [S070]
tags: [showcase, artwork]
created: 2026-12-23
updated: 2026-12-23
---

# A dark logo is hard to read on Showcase

Seen 2026-12-22 in a frame from the Ally's library.

Cause: `src/ui/showcase.cpp` draws the game's logo as it is over the wide art and its shade. Logos are made for a
light or a dark place, and nothing compares the two.

Not small, so not done with 408: the contrast to measure is against the wide art's part behind the logo under
the shade. The art and the logo are decoded apart (`SceneArt::sceneOf`), and gpu2d's `ImageLoader` keeps no
pixels, only a swatch, after the upload.

Fix to build: `ImageLoader` keeps the light of an asked-for part of a picture with its swatch; when too few of
the logo's pixels reach 3:1 against the art's part under the shade, the logo is drawn lighter, keeping its hue.
