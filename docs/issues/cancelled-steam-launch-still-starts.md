---
id: 491
title: A cancelled launch of a Steam game still starts it
status: dead-end
symptom: Cancel on the launch card says the launch was cancelled, and Steam starts the game a little later
state_items: [S016]
tags: [steam, launch, ally]
created: 2026-12-23
updated: 2026-12-23
---

Seen on the ROG Ally on 2026-12-23 with a game of the Steam client: the card was cancelled, openSU said so, and the game
came up all the same, since Steam had already been asked for it and was not told to stop.

## What the log shows

Steam did not start it. At 17:10:13 the launch was cancelled and Steam let go of the game within 0.8 s; at 17:10:18
openSU itself launched the game anew, and once more at 17:10:32 after the second cancel at 17:10:29. Each new launch is
a Play of its own (`steam -applaunch`), and `ShellApp::cancelLaunch` leaves nothing waiting that could make one. The
tests that afternoon pressed A through a test pad, the button that also is Play once the card is gone. Reopen it if a
game comes back after a cancel with no button pressed.
