---
id: 522
title: The screen turned off lights up when a game lets go of the mouse
status: resolved
symptom: the Ally's screen, picked off, comes on by itself some seconds into a game, as if somebody had touched it
state_items: []
tags: [screen-off, pointer, session]
created: 2026-12-24
updated: 2026-12-24
---

# The screen turned off lights up when a game lets go of the mouse

Seen 2026-12-24 on the Ally: two unattended runs of I Am Fish each lit the screen 26 s after the game's start, at its
title, with nobody there; openSU's log says "pointer let go" just before "the screen is on".

Cause: `ShellWindow::holdPointer` ends SDL's relative mode when the game shows its cursor; SDL then puts the pointer back
where it was, and the X server reports that as a motion of 0, 0. `ShellWindow::isTouch` took any motion of the mouse for
a touch, which wakes the screen. Shown with SDL alone in a headless Gamescope: one motion of 0, 0 after each release.

Fix: a motion of nothing is no touch.
