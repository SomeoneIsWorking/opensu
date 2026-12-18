---
id: 341
title: The volume display does not show over a game on the Ally
status: resolved
symptom: on the Ally, changing the volume while a game is in front shows no volume display
state_items: []
tags: [overlay, volume, ally, session]
created: 2026-12-18
updated: 2026-12-18
---

# The volume display does not show over a game on the Ally

The player, 2026-12-18, on the Ally: the volume bar still does not appear in games.

The Ally's session runs 0.7.2-269-ge187dc437 (started 2026-12-17 21:11), which carries 6e447da10
("the volume display shows over a game and at either end"), so that fix does not hold on the
device. To reproduce on the Ally with a game in front, then trace where the display is lost.

## Cause

`ui/shell.cpp` `Shell::draw` paints a game in view on a path of its own, which left the volume
display out; only the shell's own path painted it. 6e447da10 brought the overlay up for it, but
there was nothing in it.

## Fix

Both paths paint it through `Shell::drawVolume`.

## Proof

On the Ally, 2026-12-18, with Super Mario Sunshine in front and the volume set to 45% with
`wpctl`, Gamescope's screenshot of the screen shows the volume display at the top, reading 45%.
