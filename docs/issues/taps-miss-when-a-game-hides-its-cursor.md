---
id: 681
title: A tap misses its button while the game hides its cursor
status: in-progress
symptom: On the Ally, tapping Singleplayer on Cobblemon's title screen does nothing
state_items: []
tags: [input, touch, gamescope]
created: 2027-01-01
updated: 2027-01-01
---

# A tap misses its button while the game hides its cursor

Reported 2027-01-01 (the Ally, 0.7.2-1353): Singleplayer on Cobblemon's title screen could not be tapped; to be fixed in
openSU if it is at fault.

Measured: the taps reached the stage as clicks ("mouse button 1 down"), with the pointer at 581,391 while the button is
at 1540,512. "pointer held" had been logged and no "let go" followed.

Cause: `src/session/gamescope.cpp:gamescopeArgs` left Gamescope's touch mode at Left, so a touch is a click of its
mouse. Cobblemon hides its cursor while a controller is in use, so the window holds the pointer, and a held pointer
sends distances and never the finger's place.

Fix: the session's Gamescope passes touches on (`--default-touch-mode 4`), so the window knows a finger and lets go of
the pointer. `PointerLead` keeps the finger in the lead when SDL then reports the pointer put back, which is what
flipped the hold in 191.

The focused tests pass; not yet seen on a screen.

Left: a tap on the Ally's own screen, in a game that hides its cursor and on openSU's own pages.
