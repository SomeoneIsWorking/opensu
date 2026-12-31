---
id: 680
title: On the Mac the pointer is kept inside a full-screen game that never asked for it
status: open
symptom: with a Windows game in openSU on the Mac, the pointer cannot leave the game although the game has not locked it
state_items: [S066]
tags: [wine, mac, embed, mouse]
created: 2027-01-01
updated: 2027-01-01
---

# On the Mac the pointer is kept inside a full-screen game that never asked for it

Reported 2027-01-01 on the Mac: openSU keeps the mouse in while the game has not locked it yet. Which game was not said.

Cause, from the code and not reproduced yet: Wine's `dlls/win32u/input.c:clip_fullscreen_window` clips the pointer by itself for any
full-screen window on a single display, and a hosted game always sees a single display. winemac's `embed_clip` does not tell that clip
from the game's own `ClipCursor`, so `embed_report_pointer` says `confined` (`held` with the cursor hidden) for every full-screen
game, and `LayerHostOverlay` follows it. Came with 658.

Fix: Wine's own full-screen clip no longer counts as `confined` while the cursor shows. With the cursor hidden, a game that turns its
camera through raw input without `ClipCursor` still has to get `held` (658), so that case is checked before it changes.
