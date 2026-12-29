---
id: 426
title: A dark logo is hard to read on Showcase
status: resolved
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

The art need not be measured: white words stand on its shade in every theme, so the ground is always dark and only
the logo decides.

Fix: `litForDark` (`src/ui/logo_light.cpp`) reads each logo as it is decoded. When under a tenth of its solid pixels
reach 2:1 against a dark grey, its colours are brightened, with a little white where that is not enough (dark
violet), and a black logo turns near white. Of the 350 logos kept on the desktop this changes 15, among them both Sky
Force games, Half-Life 2, Mafia and Syberia; a red one that reads well (Postal 2) stays as it is.

Shown 2026-12-23 with the store's own logo and art of Sky Force Reloaded: the navy logo is a bright blue that reads
against the shade.

Changed 2026-12-29 (issue 608): the logo's own colours stay, and a pale glow in its shape stands behind it instead. The
same reading decides which logos get one.
