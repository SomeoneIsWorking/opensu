---
id: 665
title: A game on the Mac is not told when the player switches to another app and back
status: open
symptom: after switching away and back, Slay the Spire's music never stopped and its keys do nothing until two clicks
state_items: [S066]
tags: [wine, mac, embed, focus, keyboard]
created: 2026-12-30
updated: 2026-12-30
---

# A game on the Mac is not told when the player switches to another app and back

Reported 2026-12-30 on the Mac, in Slay the Spire. Away in another app, its music plays on as if it had the focus. Back in openSU the
keys do nothing; a click silences the music, as if the focus were lost only then, and a second click brings music and keys back.

Its picture also leaves bars above and below in openSU's window: the game had no size of the screen's own shape to choose (659).

Cause: `LayerHostOverlay` set the game's focus only when openSU's own screens opened over it, never when openSU stopped being the
app in use, and it passed on the press of ⌘ (Alt to Wine) whose release went to the other app.

Resident Evil 5 would not have come back at all: Direct3D 9 minimises a fullscreen game that loses the focus, and Wine's Mac driver
never restored a hosted one. Wine d4f98fa restores it when the focus returns (`cocoa_window.m:embedRestore`), and the game's keys and
pointer hold were seen to resume in a hidden run.

The focus now follows openSU being the app in use, held keys are let go first, and ⌘ is not passed on. Open until it has been seen in play.
