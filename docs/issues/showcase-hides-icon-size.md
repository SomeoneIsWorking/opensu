---
id: 488
title: Showcase offers no icon size
status: resolved
symptom: with the Showcase interface chosen, the icon size setting is missing from Settings and the shelf's options
state_items: [S070]
tags: [interface-styles, settings]
created: 2026-12-23
updated: 2026-12-23
---

Reported by the player on 2026-12-23: in the Showcase style the icon size setting is gone, for no reason they can see.

## Cause

`ShelfOptions::sized` offered it only for iiSU's style and Wall, because `ShowcaseLayout` drew its covers at one fixed
width and took no size.

## Fix

`ShowcaseLayout` sizes its covers by the icon size, the default being the drawing's; the art, the name and the rows
move with it, and a size is held to what lets one whole row and two covers side by side fit. The setting shows as
Cover size, as it does in Wall, in every style but Split, whose list has no covers.

Seen in a hidden run at 1280 x 800 at levels 1, 9, 14 and 20: the default as before, the least half as wide, the most
almost twice, the next row still showing under each.
