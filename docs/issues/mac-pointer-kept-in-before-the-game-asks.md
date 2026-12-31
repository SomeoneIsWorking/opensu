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

Reported 2027-01-01 on the Mac, in Resident Evil 5's menus: openSU keeps the mouse in while the game has not locked it yet. It was
also no lock at all: openSU moved the pointer back each time it left.

Cause: Wine's `dlls/win32u/input.c:clip_fullscreen_window` clips the pointer by itself for any full-screen window on a single display,
and a hosted game always sees a single display. winemac's `embed_clip` did not tell that clip from the game's own `ClipCursor`, so
`embed_report_pointer` said `confined` for every full-screen game, a second after the game let the pointer go. Came with 658.

Fixed in Wine ec21f08 (a clip of the whole screen is Wine's own and no longer counts while the cursor shows; geproton-mac
`tests/embed/client.py --menu`), and `LayerHostOverlay::confinePointer` gives the game's rectangle to macOS
(`NSWindow.mouseConfinementRect`) where a game does ask. With the cursor hidden the pointer is held as before.

Open until it has been seen in play.
